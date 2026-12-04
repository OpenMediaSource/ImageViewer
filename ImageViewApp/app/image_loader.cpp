// Image loading pipeline: the background loader used by viewer windows, the
// per-image "Image Trans" job, and the per-frame completion poll. The shared
// CPU read/convert/write core lives in image_job.cpp. UI/rendering
// integration (toasts, window lifetime) stays in app.cpp.

#include "app.h"
#include "image_loader.h"

#include "compare.h"
#include "image_gl.h"
#include "i18n.h"

#include "image.h"
#include "imageformat.h"
#include "imagehdr.h"
#include "imageio.h"
#include "imageutils.h"
#include "imagemetadata.h"
#include "log.h"
#include "imagedefines.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <mutex>
#include <new>
#include <system_error>
#include <sys/stat.h>
#include <utility>

namespace Application
{
    // ========================================================================
    // Per-image "Image Trans" background job
    // ========================================================================
    // Worker thread procedure: convert + write, then publish the result under
    // the job mutex. No OpenGL, no ImGui, and no ImageContext field mutation
    // other than the job block itself.
    static void FmtTransThreadProc(ImageContext* imgCtx)
    {
        FmtTransJob& job = imgCtx->fmtTrans;

        FmtTransResult res;
        {
            std::lock_guard<std::mutex> lock(job.mutex);
            res = job.result;
        }

        const auto startTime = std::chrono::steady_clock::now();
        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        Image::Mat out;
        HbdSourceData hbdData;
        const int hbdBits = Format::GetHighBitDepth(job.dstFormat);
        const bool hbd = hbdBits > 0;
        bool prepared = false;

        if (!job.cancel.load())
        {
            job.progress.store(30);
            if (hbd)
            {
                prepared = BuildHbdSource(res.srcPath, res.srcFormat, job.src,
                    hbdBits, hbdData, errorCode, errorMessage);
            }
            else
            {
                Image::Mat src = job.src;
                bool usedPlugin = false;
                out = ConvertImageMatAuto(src, job.dstFormat, errorCode,
                    errorMessage, &usedPlugin);
                if (usedPlugin)
                {
                    LOGD("format convert %s -> %s used the gpu plugin\n",
                        Format::MapFormatToString(src.Format()).c_str(),
                        Format::MapFormatToString(job.dstFormat).c_str());
                }
                prepared = !out.Empty();
            }
        }

        bool ok = prepared;
        if (ok && job.cancel.load())
        {
            // Cancellation is checked before the write so a pending request
            // does not truncate/replace the destination file.
            res.cancelled = true;
            ok = false;
        }
        // Encode to a sibling temp file, then publish it atomically. This
        // keeps a cancelled or failed conversion from truncating an existing
        // destination and lets cancellation take effect after a long encode.
        const std::string tempPath = job.outPath + ".tmp";
        if (ok)
        {
            job.progress.store(70);
            if (hbd)
                ok = WriteHbdImage(tempPath, hbdData, hbdBits,
                    errorCode, errorMessage);
            else
                ok = WriteImageFile(tempPath, out, job.dstFormat,
                    errorCode, errorMessage);
        }

        if (ok)
        {
            std::error_code ec;
            if (job.cancel.load())
            {
                std::filesystem::remove(tempPath, ec);
                ok = false;
            }
            else
            {
                std::filesystem::rename(tempPath, job.outPath, ec);
                if (ec)
                {
                    std::filesystem::remove(tempPath, ec);
                    errorCode = IMAGE_ERROR_FILE_WRITE_FAILED;
                    errorMessage = ImageErrorToString(errorCode);
                    ok = false;
                }
            }
        }
        else
        {
            std::error_code ec;
            std::filesystem::remove(tempPath, ec);
        }

        if (ok)
        {
            res.success = true;
            res.dstFormat = job.dstFormat;
            res.outWidth = hbd ? hbdData.width : out.Cols();
            res.outHeight = hbd ? hbdData.height : out.Rows();
            res.outBytes = ImageUtils::GetFileSize(job.outPath);
        }
        else
        {
            res.success = false;
            if (job.cancel.load())
                res.cancelled = true;
            res.error = errorMessage;
        }

        const auto endTime = std::chrono::steady_clock::now();
        res.elapsedMs =
            std::chrono::duration<double, std::milli>(endTime - startTime).count();
        res.valid = true;

        {
            std::lock_guard<std::mutex> lock(job.mutex);
            job.result = res;
        }
        job.src = Image::Mat();
        job.progress.store(100);
        job.running.store(false);
        job.completed.store(true);
    }

    void StartFmtTrans(ImageContext* imgCtx, Image::Mat src,
        int dstFormat, const std::string& outPath)
    {
        if (!imgCtx || src.Empty() || outPath.empty())
            return;

        // Reap a previous job before reusing the slot.
        DestroyFmtTrans(imgCtx);

        FmtTransJob& job = imgCtx->fmtTrans;
        FmtTransResult seed;
        seed.srcPath = imgCtx->path;
        seed.srcFormat = imgCtx->format;
        seed.srcWidth = imgCtx->width;
        seed.srcHeight = imgCtx->height;
        seed.srcBytes = imgCtx->fileSize > 0
            ? static_cast<long long>(imgCtx->fileSize) : -1;
        seed.dstFormat = dstFormat;
        seed.outPath = outPath;

        {
            std::lock_guard<std::mutex> lock(job.mutex);
            job.result = seed;
        }
        imgCtx->fmtTransResult = seed;

        job.src = src;
        job.dstFormat = dstFormat;
        job.outPath = outPath;
        job.cancel.store(false);
        job.completed.store(false);
        job.progress.store(5);
        job.running.store(true);
        job.thread = std::thread(FmtTransThreadProc, imgCtx);
    }

    bool PollFmtTrans(ImageContext* imgCtx)
    {
        if (!imgCtx)
            return false;

        FmtTransJob& job = imgCtx->fmtTrans;
        if (!job.completed.exchange(false))
            return false;

        if (job.thread.joinable())
            job.thread.join();

        {
            std::lock_guard<std::mutex> lock(job.mutex);
            imgCtx->fmtTransResult = job.result;
        }
        return true;
    }

    void CancelFmtTrans(ImageContext* imgCtx)
    {
        if (imgCtx)
            imgCtx->fmtTrans.cancel.store(true);
    }

    void DestroyFmtTrans(ImageContext* imgCtx)
    {
        if (!imgCtx)
            return;

        FmtTransJob& job = imgCtx->fmtTrans;
        job.cancel.store(true);
        if (job.thread.joinable())
            job.thread.join();
        job.src = Image::Mat();
        job.running.store(false);
        job.completed.store(false);
    }

    // ========================================================================
    // Async loading helpers
    // ========================================================================
    inline void AsyncDoneReset(std::atomic<bool>& f) { f.store(false); }
    inline void AsyncDoneSignal(std::atomic<bool>& f) { f.store(true); }
    inline bool AsyncDoneIsReady(std::atomic<bool>& f) { return f.exchange(false); }

    void AsyncThreadReap(std::thread& t) { if (t.joinable()) t.join(); }

    // Parameter block for worker thread (heap-allocated, freed by thread proc)
    struct LoadThreadParams {
        ImageContext* imgCtx;
        std::string path;
        int width;
        int height;
        int format;
        bool allowProbeFallback;
        unsigned long fileSize;
        int frameStart;
        int frameBatchCount;
    };

    // Background thread procedure 鈥?CPU-only, no OpenGL, platform-independent
    static void LoadThreadProc(LoadThreadParams* rawParams)
    {
        std::unique_ptr<LoadThreadParams> params(rawParams);

        try
        {
            params->imgCtx->loadResult = LoadImageDataAsync(
                params->path, params->width, params->height,
                params->format, params->allowProbeFallback, params->fileSize,
                params->frameStart, params->frameBatchCount);
        }
        catch (const std::bad_alloc&)
        {
            AsyncLoadResult result{};
            result.success = false;
            result.errorCode = IMAGE_ERROR_OUT_OF_MEMORY;
            result.errorMessage = "Out of memory";
            params->imgCtx->loadResult = std::move(result);
        }
        catch (const std::exception& e)
        {
            AsyncLoadResult result{};
            result.success = false;
            result.errorCode = IMAGE_ERROR_INTERNAL;
            result.errorMessage = e.what();
            params->imgCtx->loadResult = std::move(result);
        }
        catch (...)
        {
            AsyncLoadResult result{};
            result.success = false;
            result.errorCode = IMAGE_ERROR_INTERNAL;
            result.errorMessage = "Unknown error";
            params->imgCtx->loadResult = std::move(result);
        }

        // Always wake the main thread, even on failure; otherwise the window
        // would stay in the loading state forever.
        AsyncDoneSignal(params->imgCtx->loadComplete);
    }

    // ========================================================================
    // Background-thread image loader 鈥?NO OpenGL calls, NO imgCtx mutation
    // ========================================================================
    AsyncLoadResult LoadImageDataAsync(
        std::string path, int width, int height,
        int format, bool allowProbeFallback, unsigned long fileSize,
        int frameStart, int frameBatchCount)
    {
        AsyncLoadResult result;
        result.success = false;
        result.errorCode = IMAGE_ERROR_OK;

        // Metadata is independent of the pixel decode. Parse it up front on the
        // worker thread so the info panel still works when decoding fails.
        {
            struct stat st;
            if (stat(path.c_str(), &st) == 0)
                result.fileMtime = static_cast<long long>(st.st_mtime);
            if (format != Format::IMAGE_FORMAT_NONE)
            {
                Image::ImageMetadata meta;
                if (Image::ImReadMetaData(path, format, meta) ==
                    IMAGE_ERROR_OK)
                {
                    result.metadata = meta;
                }
            }
        }

        // High-bit-depth HEIF/AVIF: decode once at 16-bit, keep the samples for
        // info/export and build an 8-bit RGBA display Mat for the existing GL
        // path (HDR is tone-mapped; SDR code values are scaled to 8 bits).
        if (Format::GetHighBitDepth(format) > 0)
        {
            Image::ImageBuffer h;
            Image::ImageColorInfo color;
            ImageIO::ImageReader reader;
            reader.Load(path);
            if (reader.ReadFrame16(0, h, &color, 4) == IMAGE_ERROR_OK &&
                h.bitDepth > 8 && h.Valid())
            {
                const int w = h.width;
                const int hgt = h.height;
                const int ch = h.channels;
                Image::Mat display(w, hgt, Format::IMAGE_FORMAT_RGBA);
                bool built = false;

                const std::size_t strideBytes = h.stride
                    ? h.stride
                    : static_cast<std::size_t>(w) * ch * sizeof(uint16_t);

                const bool isPq = color.transferCode == 16;   // PQ
                const bool isHlg = color.transferCode == 18;  // HLG
                if ((isPq || isHlg) && !display.Empty() && ch >= 3)
                {
                    const ImageHdr::TransferFunction tf =
                        isPq ? ImageHdr::TRANSFER_PQ : ImageHdr::TRANSFER_HLG;
                    ImageHdr::ToneMapOptions topts =
                        ImageHdr::ResolveToneMapOptions();
                    if (color.sourcePeakNits > 0.0f)
                        topts.sourcePeakNits = color.sourcePeakNits;
                    built = ImageHdr::ToneMapHdr2Sdr(
                        h.Data16(), w, hgt, ch, static_cast<int>(strideBytes),
                        h.bitDepth, color.bt2020Primaries, tf,
                        topts, display.Data(), 4) == IMAGE_ERROR_OK;
                }
                else if (!display.Empty() && ch >= 3)
                {
                    const uint32_t maxSample = (1u << h.bitDepth) - 1u;
                    const uint16_t* src = h.Data16();
                    const std::size_t strideElems =
                        strideBytes / sizeof(uint16_t);
                    unsigned char* dst = display.Data();
                    for (int y = 0; y < hgt; ++y)
                    {
                        const uint16_t* row =
                            src + static_cast<std::size_t>(y) * strideElems;
                        for (int x = 0; x < w; ++x)
                        {
                            const std::size_t so =
                                static_cast<std::size_t>(x) *
                                static_cast<std::size_t>(ch);
                            const std::size_t doff =
                                (static_cast<std::size_t>(y) * w + x) * 4;
                            for (int c = 0; c < 3; ++c)
                            {
                                const uint32_t v = std::min<uint32_t>(
                                    row[so + c], maxSample);
                                dst[doff + c] = static_cast<unsigned char>(
                                    (v * 255u + maxSample / 2u) / maxSample);
                            }
                            dst[doff + 3] = (ch >= 4)
                                ? static_cast<unsigned char>(
                                    (std::min<uint32_t>(row[so + 3],
                                        maxSample) * 255u + maxSample / 2u) / maxSample)
                                : 255;
                        }
                    }
                    built = true;
                }

                if (built)
                {
                    result.success = true;
                    result.image = display;
                    result.oriImage = display;
                    result.width = w;
                    result.height = hgt;
                    result.channels = 4;
                    result.hbd = std::move(h);
                    result.hbdColor = color;
                    LOGI("load %d-bit HEIF image: %s (%dx%d)",
                        result.hbd.bitDepth, path.c_str(), w, hgt);
                    return result;
                }
            }
        }

        // Size validation applies to raw pixel formats only 鈥?file formats
        // carry headers, so their size never matches the pixel buffer. With
        // format == NONE the check rejects unverifiable inputs, matching the
        // previous behaviour for files whose probe failed.
        // Native multi-frame: decode a small window of frames (up to
        // frameBatchCount) and return them together. The viewer keeps at most
        // three and switches between them without touching the disk again.
        if (!Format::IsNormalFormat(format))
        {
            const unsigned int frameBytes = Format::CalculateImageSize(
                static_cast<unsigned int>(width),
                static_cast<unsigned int>(height), format);
            if (frameBytes != 0 && fileSize != 0 && fileSize % frameBytes == 0)
            {
                const int totalFrames =
                    static_cast<int>(fileSize / frameBytes);
                if (totalFrames > 1)
                {
                    const int count = std::max(1, frameBatchCount);
                    const int start = std::max(0,
                        std::min(frameStart, totalFrames - 1));
                    const int end = std::min(totalFrames, start + count);
                    result.frameStart = start;

                    int frameError = IMAGE_ERROR_OK;
                    std::string frameErrorMsg;
                    for (int i = start; i < end; ++i)
                    {
                        Image::Mat native = ReadNativeFrame(path, format,
                            width, height, i, frameError, frameErrorMsg);
                        if (native.Empty())
                            break;

                        FrameSlot slot;
                        slot.index = i;
                        slot.oriImage = native;
                        if (Format::IsGRAYFormat(native.Format()) &&
                            native.Channels() == 1)
                        {
                            slot.image = native;
                        }
                        else
                        {
                            slot.image = ConvertImageMat(native,
                                Format::IMAGE_FORMAT_RGBA, frameError,
                                frameErrorMsg);
                            if (slot.image.Empty())
                                break;
                        }
                        result.frames.push_back(std::move(slot));
                    }

                    if (!result.frames.empty())
                    {
                        result.success = true;
                        result.image = result.frames.front().image;
                        result.oriImage = result.frames.front().oriImage;
                        result.width = width;
                        result.height = height;
                        result.channels = result.image.Channels();
                        return result;
                    }
                }
            }
        }

        unsigned long expectSize = Format::IsNormalFormat(format) ? 0 : fileSize;

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        Image::Mat src = ReadSourceImage(path, format, width, height,
            expectSize, errorCode, errorMessage, allowProbeFallback);
        if (src.Empty())
        {
            result.errorCode = errorCode;
            result.errorMessage = errorMessage;
            return result;
        }

        // 8-bit grayscale has no ImConvertFormat source branch, so converting
        // to RGBA here would fail. Keep it 1-channel and let the GL upload
        // (GLTexture::UploadImage) expand gray -> RGBA on the render thread.
        Image::Mat display;
        if (Format::IsGRAYFormat(src.Format()) && src.Channels() == 1)
        {
            display = src;
        }
        else
        {
            // Convert to RGBA on this worker thread through the same shared
            // core the batch converter uses.
            display = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
                errorCode, errorMessage);
            if (display.Empty())
            {
                result.errorCode = errorCode;
                result.errorMessage = errorMessage;
                return result;
            }
        }

        result.success = true;
        result.image = display;
        result.oriImage = src;
        result.width = src.Cols();
        result.height = src.Rows();
        result.channels = display.Channels();
        return result;
    }

    bool ValidateManualImageSize(const ImageContext* imgCtx)
    {
        if (Format::IsNormalFormat(imgCtx->format))
            return true;
        if (imgCtx->width <= 0 || imgCtx->height <= 0)
            return false;

        const unsigned int expected = Format::CalculateImageSize(
            static_cast<unsigned int>(imgCtx->width),
            static_cast<unsigned int>(imgCtx->height), imgCtx->format);
        if (expected == 0)
            return false;
        // A native file may hold several back-to-back frames, so the file
        // size only has to be an exact multiple of one frame.
        return imgCtx->fileSize == 0 ||
            (static_cast<unsigned long>(expected) <= imgCtx->fileSize &&
             (imgCtx->fileSize % expected) == 0);
    }

    // ========================================================================
    // Entry point: dispatch async load if needed. Returns true if image is
    // already loaded and ready to display.
    // ========================================================================
    bool LoadImageData(ImageContext* imgCtx)
    {
        // Already loaded and no frame switch is pending.
        if (!imgCtx->image.Empty() && imgCtx->pendingFrame < 0)
        {
            return true;
        }

        // Nothing to load or already attempted and failed
        if (imgCtx->path.empty() ||
            (imgCtx->hasImageLoaded && imgCtx->pendingFrame < 0))
        {
            return false;
        }

        if (imgCtx->needsManualSettings || !imgCtx->manualSettingsValid)
            return false;

        // A raw format needs explicit dimensions.  This is the state right
        // after a failed probe: the window exists but waits for the user.
        if (!Format::IsNormalFormat(imgCtx->format) &&
            (imgCtx->width <= 0 || imgCtx->height <= 0))
        {
            return false;
        }

        // Compute the frame count for native files that were not opened
        // through the manual-settings dialog (e.g. a successful probe).
        if (imgCtx->frameCount <= 1 && !Format::IsNormalFormat(imgCtx->format) &&
            imgCtx->width > 0 && imgCtx->height > 0 && imgCtx->fileSize > 0)
        {
            const unsigned int frameBytes = Format::CalculateImageSize(
                static_cast<unsigned int>(imgCtx->width),
                static_cast<unsigned int>(imgCtx->height), imgCtx->format);
            if (frameBytes != 0 && imgCtx->fileSize % frameBytes == 0)
            {
                unsigned long freeFrames = imgCtx->fileSize / frameBytes;
                if (freeFrames > 0x7fffffffUL)
                    freeFrames = 0x7fffffffUL;
                imgCtx->frameCount = static_cast<int>(freeFrames);
            }
        }

        // Kick off async load if not already running
        if (!imgCtx->isLoading)
        {
            int frameStart = 0;
            int frameBatchCount = 1;
            if (imgCtx->frameCount > 1)
            {
                // Cache at most three frames, centered on the target so the
                // next/prev step usually hits the window.
                const int count = std::min(3, imgCtx->frameCount);
                int start = std::min(imgCtx->currentFrame - 1,
                    imgCtx->frameCount - count);
                if (start < 0)
                    start = 0;
                frameStart = start;
                frameBatchCount = count;
            }

            imgCtx->isLoading = true;
            imgCtx->cancelLoad = false;
            imgCtx->pendingFrame = -1;
            imgCtx->hbd = Image::ImageBuffer();
            imgCtx->hbdColor = Image::ImageColorInfo();
            AsyncDoneReset(imgCtx->loadComplete);

            // Build parameter block (owned by the worker; freed on completion)
            try
            {
                auto params = std::make_unique<LoadThreadParams>();
                params->imgCtx = imgCtx;
                params->path = imgCtx->path;
                params->width = imgCtx->width;
                params->height = imgCtx->height;
                params->format = imgCtx->format;
                // The viewer must use the exact probed/manual values.  A silent
                // re-probe would override the dimensions the user just typed.
                params->allowProbeFallback = false;
                params->fileSize = imgCtx->fileSize;
                params->frameStart = frameStart;
                params->frameBatchCount = frameBatchCount;

                imgCtx->loadThread = std::thread(LoadThreadProc, params.get());
                params.release();
            }
            catch (const std::bad_alloc&)
            {
                AsyncLoadResult result{};
                result.success = false;
                result.errorCode = IMAGE_ERROR_OUT_OF_MEMORY;
                result.errorMessage = "Out of memory";
                imgCtx->loadResult = std::move(result);
                AsyncDoneSignal(imgCtx->loadComplete);
            }
            catch (const std::exception& e)
            {
                AsyncLoadResult result{};
                result.success = false;
                result.errorCode = IMAGE_ERROR_INTERNAL;
                result.errorMessage = e.what();
                imgCtx->loadResult = std::move(result);
                AsyncDoneSignal(imgCtx->loadComplete);
            }
        }

        return false; // No data yet 鈥?caller shows default/loading
    }

    // ========================================================================
    // Per-frame poll: finalize completed async loads on the main thread.
    // Texture upload happens here because it requires an OpenGL context.
    // ========================================================================
    std::vector<ImageLoadFailure> PollAsyncLoads(AppContext* appCtx)
    {
        std::vector<ImageLoadFailure> failures;

        for (std::size_t i = 0; i < appCtx->imageBits.size(); ++i)
        {
            if (!appCtx->imageBits.test(i))
                continue;

            ImageContext* imgCtx = appCtx->imageContext[i];
            if (!imgCtx || !imgCtx->isLoading)
                continue;

            // Check if the async load has finished (non-blocking)
            if (!AsyncDoneIsReady(imgCtx->loadComplete))
                continue;

            // Thread has finished 鈥?reap handle and take the result
            AsyncThreadReap(imgCtx->loadThread);

            auto result = std::move(imgCtx->loadResult);
            imgCtx->isLoading = false;

            // Keep metadata even when the decode failed, so the info panel can
            // still show file / EXIF data for unreadable images.
            imgCtx->metadata = result.metadata;
            imgCtx->fileMtime = result.fileMtime;
            imgCtx->hbd = std::move(result.hbd);
            imgCtx->hbdColor = result.hbdColor;

            // A manual width/height/format edit superseded this job while it
            // was still running.  Drop the stale result and let the next
            // frame start a fresh load with the new values.
            if (imgCtx->cancelLoad)
            {
                imgCtx->cancelLoad = false;
                imgCtx->hbd = Image::ImageBuffer();
                imgCtx->hbdColor = Image::ImageColorInfo();
                imgCtx->loadResult = AsyncLoadResult();
                continue;
            }

            if (result.success)
            {
                if (!result.frames.empty())
                {
                    // Native multi-frame window: keep the decoded frames and
                    // show the one matching the requested frame index.
                    imgCtx->frameCache = std::move(result.frames);
                    imgCtx->frameBatchStart = result.frameStart;
                    int offset = imgCtx->currentFrame - imgCtx->frameBatchStart;
                    if (offset < 0 ||
                        offset >= static_cast<int>(imgCtx->frameCache.size()))
                    {
                        offset = 0;
                    }
                    const FrameSlot& slot = imgCtx->frameCache[offset];
                    imgCtx->currentFrame = slot.index;
                    imgCtx->image = slot.image;
                    imgCtx->oriImage = slot.oriImage;
                }
                else
                {
                    imgCtx->frameCache.clear();
                    imgCtx->frameBatchStart = -1;
                    imgCtx->image = result.image;
                    imgCtx->oriImage = result.oriImage;
                }
                imgCtx->pendingFrame = -1;
                imgCtx->width = result.width;
                imgCtx->height = result.height;
                imgCtx->channels = result.channels;
                imgCtx->hasImageLoaded = true;

                // Upload texture on main thread (OpenGL required)
                imgCtx->textureId = GLTexture::UploadImage(imgCtx->image,
                    imgCtx->textureId, &imgCtx->grayPixelBuffer,
                    &imgCtx->dataPtr);
                LOGI("image loaded: %s (%dx%d, %d ch, frame %d/%d)\n",
                    imgCtx->path.c_str(), imgCtx->width, imgCtx->height,
                    imgCtx->channels, imgCtx->currentFrame + 1,
                    imgCtx->frameCount);
            }
            else
            {
                imgCtx->hasImageLoaded = true;
                failures.push_back({ imgCtx->path, result.errorMessage });
                LOGI("image load failed: %s (%s)\n",
                    imgCtx->path.c_str(), result.errorMessage.c_str());
            }
        }

        return failures;
    }

    // ========================================================================
    // Compare window file bridge 鈥?reuses the shared read/convert core.
    // ========================================================================
    bool LoadImageFileForCompare(const std::string& path,
        Image::Mat* outDisplay, Image::Mat* outOri,
        int* outFormat, std::string* outError)
    {
        int width = 0, height = 0, channels = 0, format = Format::IMAGE_FORMAT_NONE;
        unsigned long fileSize = 0;
        const bool probed =
            (Image::ImProbe(path, width, height, channels, format, fileSize) == 0);

        AsyncLoadResult result = LoadImageDataAsync(path, width, height,
            probed ? format : Format::IMAGE_FORMAT_NONE, false, fileSize);

        if (!result.success)
        {
            if (outError)
                *outError = result.errorMessage.empty()
                    ? std::string(_T("Load failed")) : result.errorMessage;
            return false;
        }

        if (outDisplay)
            *outDisplay = result.image;
        if (outOri)
            *outOri = result.oriImage;
        if (outFormat)
            *outFormat = format;
        return true;
    }

    // Decode a compare pane with explicit native-format settings. The caller
    // supplies width/height/format (raw pixel dumps carry no header) and the
    // file size for the loader's size check.
    bool LoadImageFileForCompare(const std::string& path,
        int width, int height, int format, unsigned long fileSize,
        Image::Mat* outDisplay, Image::Mat* outOri,
        int* outFormat, std::string* outError)
    {
        AsyncLoadResult result = LoadImageDataAsync(path, width, height,
            format, false, fileSize);

        if (!result.success)
        {
            if (outError)
                *outError = result.errorMessage.empty()
                    ? std::string(_T("Load failed")) : result.errorMessage;
            return false;
        }

        if (outDisplay)
            *outDisplay = result.image;
        if (outOri)
            *outOri = result.oriImage;
        if (outFormat)
            *outFormat = format;
        return true;
    }
}
