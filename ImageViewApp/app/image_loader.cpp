// Image loading pipeline: synchronous read/convert/write core, the
// background loader used by viewer windows, and the per-frame completion
// poll. UI/rendering integration (toasts, window lifetime) stays in app.cpp.

#include "app.h"
#include "image_loader.h"

#include "compare.h"
#include "image_gl.h"
#include "i18n.h"

#include "image.h"
#include "imageformat.h"
#include "imageutils.h"
#include "log.h"
#include "imagedefines.h"

#include <chrono>
#include <filesystem>
#include <mutex>
#include <system_error>

namespace Application
{
    // ========================================================================
    // Shared per-file conversion core — used by the async image open path,
    // the per-image "Image Trans" action and BatchConvertThreadProc, so all
    // three go through one read/convert/write implementation.
    // ========================================================================
    static std::mutex g_imageReadMutex;

    // Read the source image: normal (file) formats are decoded directly; raw
    // pixel formats are read with the given dimensions (validated against
    // expectedFileSize unless it is 0). On failure the file is re-probed and,
    // when a raw format is detected, read again with the probed dimensions.
    // Returns an empty Mat on failure (errorCode/errorMessage describe why).
    Image::Mat ReadSourceImage(const std::string& path,
        int inFormat, int width, int height, unsigned long expectedFileSize,
        int& errorCode, std::string& errorMessage)
    {
        // Serializes the library's function-static decode buffers (XbmRead,
        // QoiRead, raw ImRead) across the open worker threads and the batch
        // conversion thread.
        std::lock_guard<std::mutex> lock(g_imageReadMutex);
        Image::Mat img;

        if (Format::IsNormalFormat(inFormat))
        {
            img = Image::ImRead(path);
        }
        else if (Format::IsYUVFormat(inFormat) ||
            Format::IsRGBFormat(inFormat) ||
            Format::IsRAWFormat(inFormat) ||
            Format::IsGRAYFormat(inFormat))
        {
            unsigned int srcSize = Format::CalculateImageSize(width, height, inFormat);
            if (expectedFileSize != 0 &&
                (srcSize == 0 || expectedFileSize != (unsigned long)srcSize))
            {
                errorCode = IMAGE_ERROR_INVALID_SIZE;
                errorMessage = _T("File size mismatch with expected image dimensions");
                return Image::Mat();
            }
            img = Image::ImRead(path, width, height, inFormat);
        }

        if (img.Empty())
        {
            // Probe fallback — only raw pixel formats have a fixed raw size;
            // re-reading file formats (PNG/JPEG/XBM/HDR/SVG, ...) through the
            // raw overload is meaningless and the raw ImRead rejects them.
            int w = 0, h = 0, ch = 0, fmt = 0;
            unsigned long fsize = 0;
            if (Image::ImProbe(path, w, h, ch, fmt, fsize) == 0 &&
                !Format::IsNormalFormat(fmt))
            {
                errorCode = IMAGE_ERROR_OK;
                errorMessage.clear();
                img = Image::ImRead(path, w, h, fmt);
            }
        }

        if (img.Empty() && errorCode == IMAGE_ERROR_OK)
        {
            errorCode = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            errorMessage = _T("Failed to read source image");
        }
        return img;
    }

    // Convert a source Mat to dstFormat: same-format input is returned as-is;
    // normal (file) targets go through an RGBA intermediate (the encoders
    // consume RGBA), raw targets are converted directly. Returns an owning
    // Mat; empty on failure.
    Image::Mat ConvertImageMat(Image::Mat& src, int dstFormat,
        int& errorCode, std::string& errorMessage)
    {
        if (src.Empty())
        {
            errorCode = IMAGE_ERROR_NULL_POINTER;
            errorMessage = _T("Empty source image");
            return Image::Mat();
        }
        if (src.Format() == dstFormat)
        {
            return src;
        }
        if ((Format::IsYUVFormat(dstFormat) || Format::IsRGBFormat(dstFormat) ||
            Format::IsRAWFormat(dstFormat)) &&
            Format::CalculateImageSize(src.Cols(), src.Rows(), dstFormat) == 0)
        {
            errorCode = IMAGE_ERROR_INVALID_SIZE;
            errorMessage = _T("Unsupported target format size");
            return Image::Mat();
        }

        int convertFormat = Format::IsNormalFormat(dstFormat)
            ? Format::IMAGE_FORMAT_RGBA : dstFormat;
        // Must use the ImgFormat overload: passing the int format constant to
        // Mat(cols, rows, channels, depth) would set channels_ to the raw enum
        // value (e.g. 67 for RGBA) and format_ to NONE.
        Image::Mat dst(src.Cols(), src.Rows(),
            static_cast<Format::ImgFormat>(convertFormat));
        int ret = Image::ImConvert(src.Cols(), src.Rows(), src.Format(),
            src.Data(), convertFormat, dst.Data());
        if (ret != 0)
        {
            errorCode = ret;
            errorMessage = ImageErrorToString(ret);
            return Image::Mat();
        }
        return dst;
    }

    // Write a converted Mat to disk: normal targets encode via ImWrite's Mat
    // path, raw targets dump the raw buffer.
    bool WriteImageFile(const std::string& path, Image::Mat& mat,
        int dstFormat, int& errorCode, std::string& errorMessage)
    {
        int ret;
        if (Format::IsNormalFormat(dstFormat))
            ret = Image::ImWrite(path, mat, dstFormat);
        else
            ret = Image::ImWrite(path, mat.Cols(), mat.Rows(), dstFormat, mat.Data());
        if (ret != 0)
        {
            errorCode = ret;
            errorMessage = ImageErrorToString(ret);
            return false;
        }
        return true;
    }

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

        if (!job.cancel.load())
        {
            job.progress.store(30);
            Image::Mat src = job.src;
            out = ConvertImageMat(src, job.dstFormat, errorCode, errorMessage);
        }

        bool ok = !out.Empty();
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
            res.outWidth = out.Cols();
            res.outHeight = out.Rows();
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
        bool hasProbed;
        unsigned long fileSize;
    };

    // Background thread procedure — CPU-only, no OpenGL, platform-independent
    static void LoadThreadProc(LoadThreadParams* p)
    {
        p->imgCtx->loadResult = LoadImageDataAsync(
            p->path, p->width, p->height,
            p->format, p->hasProbed, p->fileSize);

        AsyncDoneSignal(p->imgCtx->loadComplete);
        delete p;
    }

    // ========================================================================
    // Background-thread image loader — NO OpenGL calls, NO imgCtx mutation
    // ========================================================================
    AsyncLoadResult LoadImageDataAsync(
        std::string path, int width, int height,
        int format, bool /*hasProbed*/, unsigned long fileSize)
    {
        AsyncLoadResult result;
        result.success = false;
        result.errorCode = IMAGE_ERROR_OK;

        // Size validation applies to raw pixel formats only — file formats
        // carry headers, so their size never matches the pixel buffer. With
        // format == NONE the check rejects unverifiable inputs, matching the
        // previous behaviour for files whose probe failed.
        unsigned long expectSize = Format::IsNormalFormat(format) ? 0 : fileSize;

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        Image::Mat src = ReadSourceImage(path, format, width, height,
            expectSize, errorCode, errorMessage);
        if (src.Empty())
        {
            result.errorCode = errorCode;
            result.errorMessage = errorMessage;
            return result;
        }

        // 8-bit grayscale has no ImConvert source branch, so converting to
        // RGBA here would fail. Keep it 1-channel and let the GL upload
        // (GLTexture::UploadImage) expand gray -> RGBA on the render thread.
        Image::Mat display;
        if (Format::IsGRAYFormat(src.Format()) && src.Channels() == 1)
        {
            display = src;
        }
        else
        {
            // Convert to RGBA on this worker thread through the same shared
            // core the batch converter uses; GPU is handled inside ImConvert.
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

        // Kick off async load if not already running
        if (!imgCtx->isLoading)
        {
            imgCtx->isLoading = true;
            AsyncDoneReset(imgCtx->loadComplete);

            // Build parameter block (freed by thread proc)
            LoadThreadParams* params = new LoadThreadParams();
            params->imgCtx = imgCtx;
            params->path = imgCtx->path;
            params->width = imgCtx->width;
            params->height = imgCtx->height;
            params->format = imgCtx->format;
            params->hasProbed = imgCtx->hasImageProbed;
            params->fileSize = imgCtx->fileSize;

            imgCtx->loadThread = std::thread(LoadThreadProc, params);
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
            probed ? format : Format::IMAGE_FORMAT_NONE, probed, fileSize);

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
