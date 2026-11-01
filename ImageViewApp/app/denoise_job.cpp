// Single-image denoise worker for the viewer's image window.

#include "denoise_job.h"

#include "image_job.h"
#include "i18n.h"

#include "imageformat.h"
#include "imagedefines.h"
#include "imageutils.h"
#include "log.h"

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

    std::string BuildDenoiseOutputPath(const std::string& inputPath,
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
            PathStem(inputPath) + kDenoiseSuffix + "." + extension);
    }

    DenoiseResult DenoiseJob::SnapshotResult()
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        DenoiseResult copy = result_;
        if (running_.load())
            copy.status = DENOISE_STATUS_RUNNING;
        return copy;
    }

    void DenoiseJob::SetPhase(const std::string& key, int progress)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.phaseKey = key;
        result_.progress = progress;
    }

    void DenoiseJob::Finish(DenoiseStatus status, std::string outputPath,
        std::string errorMessage, int srcW, int srcH, int dstW, int dstH,
        int srcFormat, int dstFormat)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.status = status;
        result_.outputPath = std::move(outputPath);
        result_.errorMessage = std::move(errorMessage);
        result_.phaseKey.clear();
        result_.progress = status == DENOISE_STATUS_SUCCESS ? 100 : 0;
        result_.srcWidth = srcW;
        result_.srcHeight = srcH;
        result_.dstWidth = dstW;
        result_.dstHeight = dstH;
        result_.srcFormat = srcFormat;
        result_.dstFormat = dstFormat;
    }

    void DenoiseJob::Start(const DenoiseSettings& settings, Image::Mat src,
        int srcFormat)
    {
        if (running_.load() || src.Empty())
            return;
        Join();
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            DenoiseResult fresh;
            fresh.status = DENOISE_STATUS_RUNNING;
            fresh.phaseKey = "Denoising...";
            fresh.progress = 5;
            fresh.outputPath = settings.inputPath;
            fresh.srcWidth = src.Cols();
            fresh.srcHeight = src.Rows();
            fresh.srcFormat = srcFormat;
            result_ = fresh;
        }
        cancel_ = false;
        completed_ = false;
        running_ = true;
        thread_ = std::thread(&DenoiseJob::Run, this, settings, src,
            srcFormat);
    }

    void DenoiseJob::Cancel()
    {
        cancel_ = true;
    }

    void DenoiseJob::Join()
    {
        if (thread_.joinable())
            thread_.join();
    }

    bool DenoiseJob::IsRunning() const
    {
        return running_.load();
    }

    bool DenoiseJob::Poll(DenoiseResult& out)
    {
        if (!completed_.exchange(false))
            return false;
        Join();
        out = SnapshotResult();
        return true;
    }

    void DenoiseJob::Run(DenoiseJob* job, DenoiseSettings settings,
        Image::Mat src, int srcFormat)
    {
        if (src.Empty() || srcFormat == 0)
        {
            job->Finish(DENOISE_STATUS_FAILED, std::string(),
                _T("Source image is not available"), 0, 0, 0, 0, srcFormat, 0);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        const int srcW = src.Cols();
        const int srcH = src.Rows();
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = BuildDenoiseOutputPath(settings.inputPath,
            settings.outputDir, outFormat);

        if (job->cancel_.load())
        {
            job->Finish(DENOISE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->SetPhase("Denoising...", 25);
        Image::Mat denoised(srcW, srcH,
            static_cast<Format::ImgFormat>(srcFormat));
        if (denoised.Empty())
        {
            job->Finish(DENOISE_STATUS_FAILED, std::string(),
                _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                srcFormat, outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        if (Image::ImDenoise(srcW, srcH, srcFormat, src.Data(),
            denoised.Data(), settings.algorithm) != 0)
        {
            job->Finish(DENOISE_STATUS_FAILED, outPath,
                _T("Denoise failed"), srcW, srcH, srcW, srcH,
                srcFormat, outFormat);
            LOGE("denoise: ImDenoise failed for %s", outPath.c_str());
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        if (job->cancel_.load())
        {
            job->Finish(DENOISE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, srcW, srcH,
                srcFormat, outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        Image::Mat output = denoised;
        if (outFormat != srcFormat)
        {
            job->SetPhase("Converting output...", 65);
            output = ConvertImageMat(denoised, outFormat, errorCode,
                errorMessage);
            if (output.Empty())
            {
                job->Finish(DENOISE_STATUS_FAILED, outPath,
                    errorMessage.empty()
                        ? _T("Failed to convert denoised image")
                        : errorMessage,
                    srcW, srcH, srcW, srcH, srcFormat, outFormat);
                job->running_ = false;
                job->completed_ = true;
                return;
            }
        }

        if (job->cancel_.load())
        {
            job->Finish(DENOISE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, srcW, srcH,
                srcFormat, outFormat);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->SetPhase("Writing output...", 85);
        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        if (!WriteImageFile(outPath, output, outFormat, errorCode,
            errorMessage))
        {
            job->Finish(DENOISE_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, srcW, srcH, srcFormat, outFormat);
            LOGE("denoise: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->Finish(DENOISE_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, srcW, srcH, srcFormat, outFormat);
        LOGI("denoise: %s %dx%d algo %d -> %s", settings.inputPath.c_str(),
            srcW, srcH, settings.algorithm, outPath.c_str());
        job->running_ = false;
        job->completed_ = true;
    }

} // namespace Application
