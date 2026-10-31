// Single-image Anime4K restore worker.
//
// Reads the source image, converts it to RGBA, runs the public ImageGL::GlRestore
// pipeline at the source resolution (no rescaling) and writes the result file.
// There is intentionally no CPU fallback: restore has no CPU equivalent, so a
// missing OpenGL 3.3 environment surfaces as a normal failure.

#include "restore_job.h"

#include "i18n.h"

#include "glrestore.h"
#include "imagedefines.h"
#include "imageformat.h"
#include "imageutils.h"
#include "log.h"

#include <exception>

namespace Application
{
    namespace
    {
        std::string JoinDir(const std::string& directory,
            const std::string& name)
        {
#ifdef _WIN32
            const char separator = '\\';
#else
            const char separator = '/';
#endif
            if (directory.empty())
                return name;
            const char last = directory.back();
            if (last == '/' || last == '\\')
                return directory + name;
            return directory + separator + name;
        }

        std::string PathStem(const std::string& inputPath)
        {
            std::string fileName = ImageUtils::GetFileName(inputPath);
            const size_t dot = fileName.find_last_of('.');
            std::string stem = (dot == std::string::npos || dot == 0)
                ? fileName : fileName.substr(0, dot);
            if (stem.empty())
                stem = "image";
            return stem;
        }

        std::string OriginalExtension(const std::string& inputPath)
        {
            std::string extension = ImageUtils::GetFileExtension(inputPath);
            if (extension.empty())
                return "png";
            if (extension.front() == '.')
                extension.erase(extension.begin());
            return extension;
        }
    }

    std::string BuildRestoreOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        std::string directory = outputDir;
        if (directory.empty())
        {
            const size_t slash = inputPath.find_last_of("/\\");
            directory = (slash == std::string::npos)
                ? std::string() : inputPath.substr(0, slash);
        }

        std::string extension;
        if (outputFormat != 0)
        {
            const std::vector<std::string> formats =
                Format::GetExtensionsFromFormat(outputFormat);
            if (!formats.empty())
                extension = formats.front();
        }
        else
        {
            extension = OriginalExtension(inputPath);
        }
        if (extension.empty())
            extension = "bin";
        if (extension.front() == '.')
            extension.erase(extension.begin());

        return JoinDir(directory,
            PathStem(inputPath) + kRestoreSuffix + "." + extension);
    }

    // ========================================================================
    // RestoreJob
    // ========================================================================
    RestoreResult RestoreJob::SnapshotResult()
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        RestoreResult copy = result_;
        if (running_.load())
            copy.status = RESTORE_STATUS_RUNNING;
        return copy;
    }

    void RestoreJob::SetPhase(const std::string& key)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.phaseKey = key;
    }

    void RestoreJob::Finish(RestoreStatus status, std::string outputPath,
        std::string errorMessage, int srcW, int srcH, int dstW, int dstH)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.status = status;
        result_.outputPath = std::move(outputPath);
        result_.errorMessage = std::move(errorMessage);
        result_.usedAnime4K = (status == RESTORE_STATUS_SUCCESS);
        result_.srcWidth = srcW;
        result_.srcHeight = srcH;
        result_.dstWidth = dstW;
        result_.dstHeight = dstH;
    }

    void RestoreJob::Start()
    {
        if (running_.load() || settings.inputPath.empty())
            return;
        Join();
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            RestoreResult fresh;
            fresh.status = RESTORE_STATUS_RUNNING;
            fresh.phaseKey = "Loading image...";
            fresh.outputPath = settings.inputPath;
            result_ = fresh;
        }
        running_ = true;
        thread_ = std::thread(&RestoreJob::Run, this, settings);
    }

    void RestoreJob::Cancel()
    {
        running_ = false;
    }

    void RestoreJob::Join()
    {
        if (thread_.joinable())
            thread_.join();
    }

    bool RestoreJob::IsRunning() const
    {
        return running_.load();
    }

    void RestoreJob::Run(RestoreJob* job, RestoreSettings settings)
    {
        const std::string inPath = settings.inputPath;
        if (!job->running_.load())
        {
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                _T("Cancelled"), 0, 0, 0, 0);
            job->running_ = false;
            return;
        }

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        job->SetPhase("Loading image...");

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
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                _T("Unsupported source format"), 0, 0, 0, 0);
            job->running_ = false;
            return;
        }

        Image::Mat src = Image::ImRead(inPath);
        if (src.Empty())
        {
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                _T("Failed to read source image"), srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }
        // Trust the decoded Mat over the probed dimensions.
        srcW = src.Cols();
        srcH = src.Rows();

        if (!job->running_.load())
        {
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }

        job->SetPhase("Converting to RGBA...");
        Image::Mat rgba = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
            errorCode, errorMessage);
        if (rgba.Empty())
        {
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                errorMessage.empty()
                    ? _T("Failed to convert source image") : errorMessage,
                srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }

        if (!job->running_.load())
        {
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }

        // Restore runs at the source resolution: dst == src.
        const int dstW = srcW;
        const int dstH = srcH;

        job->SetPhase("Restoring...");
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
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                ImageGL::GlRestoreLastError(), srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }
        if (!ImageGL::GlRestoreIsAvailable())
        {
            const char* lastError = ImageGL::GlRestoreLastError();
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("Anime4K is not available"),
                srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }

        Image::Mat dst(dstW, dstH,
            static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
        if (dst.Empty())
        {
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                _T("Failed to allocate target image"), srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }

        if (ImageGL::GlRestore(rgba.Data(), srcW, srcH, dst.Data()) != 0)
        {
            const char* lastError = ImageGL::GlRestoreLastError();
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("Anime4K restore failed"),
                srcW, srcH, 0, 0);
            LOGE("restore: GlRestore failed for %s (%s)", inPath.c_str(),
                ImageGL::GlRestoreLastError());
            job->running_ = false;
            return;
        }

        if (!job->running_.load())
        {
            job->Finish(RESTORE_STATUS_FAILED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }

        job->SetPhase("Writing output...");
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = BuildRestoreOutputPath(inPath,
            settings.outputDir, outFormat);

        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        if (!WriteImageFile(outPath, dst, outFormat, errorCode,
            errorMessage))
        {
            job->Finish(RESTORE_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, dstW, dstH);
            LOGE("restore: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            job->running_ = false;
            return;
        }

        job->Finish(RESTORE_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, dstW, dstH);
        LOGI("restore: %s %dx%d -> %dx%d via mode %d", outPath.c_str(),
            srcW, srcH, dstW, dstH, settings.restoreMode);
        job->running_ = false;
    }

} // namespace Application
