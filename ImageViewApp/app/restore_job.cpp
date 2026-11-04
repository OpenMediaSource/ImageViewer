// Single-image Anime4K restore worker.
//
// Reads the source image, converts it to RGBA, runs the public ImageGL::GlRestore
// pipeline at the source resolution (no rescaling) and writes the result file.
// There is intentionally no CPU fallback: restore has no CPU equivalent, so a
// missing OpenGL 3.3 environment surfaces as a normal failure.

#include "restore_job.h"

#include "i18n.h"
#include "job_utils.h"

#include "glrestore.h"
#include "imagedefines.h"
#include "imageformat.h"
#include "log.h"

#include <utility>

namespace Application
{
    std::string BuildRestoreOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        return BuildOutputPath(inputPath, outputDir, kRestoreSuffix,
            OutputExtension(inputPath, outputFormat));
    }

    void RestoreJob::Start()
    {
        if (IsRunning() || settings.inputPath.empty())
            return;

        runSettings_ = settings;

        JobResult fresh;
        fresh.phaseKey = "Loading image...";
        fresh.outputPath = settings.inputPath;

        if (!PrepareStart(std::move(fresh)))
            return;
        Launch();
    }

    void RestoreJob::Run()
    {
        const RestoreSettings& settings = runSettings_;
        const std::string inPath = settings.inputPath;

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), 0, 0, 0, 0, 0, 0, false);
            return;
        }

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        SetPhase("Loading image...");

        // Probe the file: this mode only handles normal (header-carrying)
        // image formats — raw pixel data has no headers to probe.
        int srcW = 0, srcH = 0, channels = 0, srcFormat = 0;
        unsigned long fileSize = 0;
        if (Image::ImProbe(inPath, srcW, srcH, channels, srcFormat,
            fileSize) != 0)
            srcFormat = Format::IMAGE_FORMAT_NONE;

        if (!Format::IsNormalFormat(srcFormat) || srcW <= 0 || srcH <= 0)
        {
            LOGE("restore: unsupported source format %d for %s",
                srcFormat, inPath.c_str());
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Unsupported source format"), 0, 0, 0, 0, 0, 0, false);
            return;
        }

        Image::Mat src = Image::ImRead(inPath);
        if (src.Empty())
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Failed to read source image"), srcW, srcH, 0, 0,
                0, 0, false);
            return;
        }
        // Trust the decoded Mat over the probed dimensions.
        srcW = src.Cols();
        srcH = src.Rows();

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, 0, 0, false);
            return;
        }

        SetPhase("Converting to RGBA...");
        Image::Mat rgba = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
            errorCode, errorMessage);
        if (rgba.Empty())
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                errorMessage.empty()
                    ? _T("Failed to convert source image") : errorMessage,
                srcW, srcH, 0, 0, 0, 0, false);
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, 0, 0, false);
            return;
        }

        // Restore runs at the source resolution: dst == src.
        const int dstW = srcW;
        const int dstH = srcH;

        SetPhase("Restoring...");
        ImageGL::GlRestoreConfig config = {};
        config.struct_size = static_cast<int>(sizeof(config));
        config.enabled = 1;
        config.mode = static_cast<ImageGL::GlRestoreMode>(settings.restoreMode);
        config.chain = nullptr;
        config.backend = ImageGL::GL_GPU_BACKEND_AUTO;
        config.max_texture_mb = settings.maxTextureMb;
        config.debug_log = 0;
        if (ImageGL::GlRestoreConfigure(&config) != 0)
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                ImageGL::GlRestoreLastError(), srcW, srcH, 0, 0,
                0, 0, false);
            return;
        }
        if (!ImageGL::GlRestoreIsAvailable())
        {
            const char* lastError = ImageGL::GlRestoreLastError();
            Finish(JOB_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("Anime4K is not available"),
                srcW, srcH, 0, 0, 0, 0, false);
            return;
        }

        Image::Mat dst(dstW, dstH,
            static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
        if (dst.Empty())
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                0, 0, false);
            return;
        }

        if (ImageGL::GlRestore(rgba.Data(), srcW, srcH, dst.Data()) != 0)
        {
            const char* lastError = ImageGL::GlRestoreLastError();
            Finish(JOB_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("Anime4K restore failed"),
                srcW, srcH, 0, 0, 0, 0, false);
            LOGE("restore: GlRestore failed for %s (%s)", inPath.c_str(),
                ImageGL::GlRestoreLastError());
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, 0, 0, false);
            return;
        }

        SetPhase("Writing output...");
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = BuildRestoreOutputPath(inPath,
            settings.outputDir, outFormat);

        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        if (!WriteImageFile(outPath, dst, outFormat, errorCode,
            errorMessage))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, dstW, dstH, 0, 0, false);
            LOGE("restore: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, dstW, dstH, 0, 0, true);
        LOGI("restore: %s %dx%d -> %dx%d via mode %d", outPath.c_str(),
            srcW, srcH, dstW, dstH, settings.restoreMode);
    }

} // namespace Application
