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
                out = ConvertImageMat(src, job.dstFormat, errorCode, errorMessage);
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
    };

    // Background thread procedure — CPU-only, no OpenGL, platform-independent
    static void LoadThreadProc(LoadThreadParams* rawParams)
    {
        std::unique_ptr<LoadThreadParams> params(rawParams);

        try
        {
            params->imgCtx->loadResult = LoadImageDataAsync(
                params->path, params->width, params->height,
                params->format, params->allowProbeFallback, params->fileSize);
        }
        catch (const std::bad_alloc&)
        {
            AsyncLoadResult result{};
            result.success = false;
            result.errorCode = IMAGE_ERROR_OUT_OF_MEMORY;
            result.errorMessage = "Out of memory";
            params->imgCtx->loadResult = result;
        }
        catch (const std::exception& e)
        {
            AsyncLoadResult result{};
            result.success = false;
            result.errorCode = IMAGE_ERROR_INTERNAL;
            result.errorMessage = e.what();
            params->imgCtx->loadResult = result;
        }
        catch (...)
        {
            AsyncLoadResult result{};
            result.success = false;
            result.errorCode = IMAGE_ERROR_INTERNAL;
            result.errorMessage = "Unknown error";
            params->imgCtx->loadResult = result;
        }

        // Always wake the main thread, even on failure; otherwise the window
        // would stay in the loading state forever.
        AsyncDoneSignal(params->imgCtx->loadComplete);
    }

    // ========================================================================
    // Background-thread image loader — NO OpenGL calls, NO imgCtx mutation
    // ========================================================================
    AsyncLoadResult LoadImageDataAsync(
        std::string path, int width, int height,
        int format, bool allowProbeFallback, unsigned long fileSize)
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
            HeifImage16 h;
            if (HeifRead16(path.c_str(), h, 4) == IMAGE_ERROR_OK &&
                h.bitsPerChannel > 8 && !h.samples.empty())
            {
                const int w = h.width;
                const int hgt = h.height;
                const int ch = h.channels;
                Image::Mat display(w, hgt, Format::IMAGE_FORMAT_RGBA);
                bool built = false;

                const bool isPq = h.transferCode == 16;   // PQ
                const bool isHlg = h.transferCode == 18;  // HLG
                if ((isPq || isHlg) && !display.Empty() && ch >= 3)
                {
                    const ImageHdr::TransferFunction tf =
                        isPq ? ImageHdr::TRANSFER_PQ : ImageHdr::TRANSFER_HLG;
                    const int srcStride = w * ch *
                        static_cast<int>(sizeof(uint16_t));
                    ImageHdr::ToneMapOptions topts =
                        ImageHdr::ResolveToneMapOptions();
                    if (h.sourcePeakNits > 0.0f)
                        topts.sourcePeakNits = h.sourcePeakNits;
                    built = ImageHdr::ToneMapHdr2Sdr(
                        h.samples.data(), w, hgt, ch, srcStride,
                        h.bitsPerChannel, h.bt2020Primaries, tf,
                        topts, display.Data(), 4) == IMAGE_ERROR_OK;
                }
                else if (!display.Empty() && ch >= 3)
                {
                    const uint32_t maxSample =
                        (1u << h.bitsPerChannel) - 1u;
                    const std::size_t pixels =
                        static_cast<std::size_t>(w) * hgt;
                    unsigned char* dst = display.Data();
                    for (std::size_t i = 0; i < pixels; ++i)
                    {
                        const std::size_t so = i * static_cast<std::size_t>(ch);
                        const std::size_t doff = i * 4;
                        for (int c = 0; c < 3; ++c)
                        {
                            const uint32_t v = std::min<uint32_t>(
                                h.samples[so + c], maxSample);
                            dst[doff + c] = static_cast<unsigned char>(
                                (v * 255u + maxSample / 2u) / maxSample);
                        }
                        dst[doff + 3] = (ch >= 4)
                            ? static_cast<unsigned char>(
                                (std::min<uint32_t>(h.samples[so + 3],
                                    maxSample) * 255u + maxSample / 2u) / maxSample)
                            : 255;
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
                    LOGI("load %d-bit HEIF image: %s (%dx%d)", 
                        result.hbd.bitsPerChannel, path.c_str(), w, hgt);
                    return result;
                }
            }
        }

        // Size validation applies to raw pixel formats only — file formats
        // carry headers, so their size never matches the pixel buffer. With
        // format == NONE the check rejects unverifiable inputs, matching the
        // previous behaviour for files whose probe failed.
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
            // core the batch converter uses; GPU is handled inside ImConvertFormat.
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
        return imgCtx->fileSize == 0 ||
            static_cast<unsigned long>(expected) == imgCtx->fileSize;
    }

    // ========================================================================
    // Entry point: dispatch async load if needed. Returns true if image is
    // already loaded and ready to display.
    // ========================================================================
    bool LoadImageData(ImageContext* imgCtx)
    {
        // Already loaded — ready to display
        if (!imgCtx->image.Empty())
        {
            return true;
        }

        // Nothing to load or already attempted and failed
        if (imgCtx->path.empty() || imgCtx->hasImageLoaded)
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

        // Kick off async load if not already running
        if (!imgCtx->isLoading)
        {
            imgCtx->isLoading = true;
            imgCtx->cancelLoad = false;
            imgCtx->hbd = HeifImage16();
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

                imgCtx->loadThread = std::thread(LoadThreadProc, params.get());
                params.release();
            }
            catch (const std::bad_alloc&)
            {
                AsyncLoadResult result{};
                result.success = false;
                result.errorCode = IMAGE_ERROR_OUT_OF_MEMORY;
                result.errorMessage = "Out of memory";
                imgCtx->loadResult = result;
                AsyncDoneSignal(imgCtx->loadComplete);
            }
            catch (const std::exception& e)
            {
                AsyncLoadResult result{};
                result.success = false;
                result.errorCode = IMAGE_ERROR_INTERNAL;
                result.errorMessage = e.what();
                imgCtx->loadResult = result;
                AsyncDoneSignal(imgCtx->loadComplete);
            }
        }

        return false; // No data yet — caller shows default/loading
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

            // Thread has finished — reap handle and take the result
            AsyncThreadReap(imgCtx->loadThread);

            auto result = imgCtx->loadResult;
            imgCtx->isLoading = false;

            // Keep metadata even when the decode failed, so the info panel can
            // still show file / EXIF data for unreadable images.
            imgCtx->metadata = result.metadata;
            imgCtx->fileMtime = result.fileMtime;
            imgCtx->hbd = std::move(result.hbd);

            // A manual width/height/format edit superseded this job while it
            // was still running.  Drop the stale result and let the next
            // frame start a fresh load with the new values.
            if (imgCtx->cancelLoad)
            {
                imgCtx->cancelLoad = false;
                imgCtx->hbd = HeifImage16();
                imgCtx->loadResult = AsyncLoadResult();
                continue;
            }

            if (result.success)
            {
                imgCtx->image = result.image;
                imgCtx->oriImage = result.oriImage;
                imgCtx->width = result.width;
                imgCtx->height = result.height;
                imgCtx->channels = result.channels;
                imgCtx->hasImageLoaded = true;

                // Upload texture on main thread (OpenGL required)
                imgCtx->textureId = GLTexture::UploadImage(imgCtx->image,
                    imgCtx->textureId, &imgCtx->grayPixelBuffer,
                    &imgCtx->dataPtr);
                LOGI("image loaded: %s (%dx%d, %d ch)\n",
                    imgCtx->path.c_str(), imgCtx->width, imgCtx->height,
                    imgCtx->channels);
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
    // Compare window file bridge — reuses the shared read/convert core.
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
