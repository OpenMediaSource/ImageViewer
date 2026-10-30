// Single-image Anime4K super-resolution worker.
//
// Reads the source image, converts it to RGBA, runs the public ImageGL::GlScale
// (Anime4K) pipeline into the 4K target box and writes the result file. This
// file must never call Image::ImScale — the whole point of the mode is the
// Anime4K GPU pipeline.

#include "superres_job.h"

#include "i18n.h"

#include "glscale.h"
#include "imagedefines.h"
#include "imageformat.h"
#include "imageprocess.h"
#include "imageutils.h"
#include "log.h"

#include <cctype>
#include <cmath>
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

        Image::Mat ScaleRgbaBicubic(Image::Mat& src,
            int dstWidth, int dstHeight)
        {
            Image::Mat result(dstWidth, dstHeight,
                static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
            if (result.Empty())
                return result;

            ImageProcess::ImageBufferView srcView;
            srcView.data = src.Data();
            srcView.width = src.Cols();
            srcView.height = src.Rows();
            srcView.format = src.Format();

            ImageProcess::ImageBufferView dstView;
            dstView.data = result.Data();
            dstView.width = dstWidth;
            dstView.height = dstHeight;
            dstView.format = Format::IMAGE_FORMAT_RGBA;

            ImageProcess::ScaleOptions options;
            options.borderMode = ImageProcess::BorderMode::Clamp;
            options.interpolation = ImageProcess::Interpolation::Bicubic;
            if (ImageProcess::ScaleImage(srcView, dstView, options) != 0)
                return Image::Mat();
            return result;
        }
    }

    void ComputeSuperResTargetSize(int srcWidth, int srcHeight,
        int& dstWidth, int& dstHeight)
    {
        dstWidth = 0;
        dstHeight = 0;
        if (srcWidth <= 0 || srcHeight <= 0)
            return;

        const double scale = std::min(
            static_cast<double>(kSuperResTargetWidth) / srcWidth,
            static_cast<double>(kSuperResTargetHeight) / srcHeight);
        double width = std::lround(srcWidth * scale);
        double height = std::lround(srcHeight * scale);
        if (width < 1.0)
            width = 1.0;
        if (height < 1.0)
            height = 1.0;
        dstWidth = static_cast<int>(width);
        dstHeight = static_cast<int>(height);
    }

    std::string BuildSuperResOutputPath(const std::string& inputPath,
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
            PathStem(inputPath) + kSuperResSuffix + "." + extension);
    }

    // ========================================================================
    // SuperResJob
    // ========================================================================
    SuperResResult SuperResJob::SnapshotResult()
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        SuperResResult copy = result_;
        if (running_.load())
            copy.status = SUPERRES_STATUS_RUNNING;
        return copy;
    }

    void SuperResJob::SetPhase(const std::string& key)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.phaseKey = key;
    }

    void SuperResJob::Finish(SuperResStatus status, std::string outputPath,
        std::string errorMessage, bool usedAnime4K,
        int srcW, int srcH, int dstW, int dstH)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.status = status;
        result_.outputPath = std::move(outputPath);
        result_.errorMessage = std::move(errorMessage);
        result_.usedAnime4K = usedAnime4K;
        result_.srcWidth = srcW;
        result_.srcHeight = srcH;
        result_.dstWidth = dstW;
        result_.dstHeight = dstH;
    }

    void SuperResJob::Start()
    {
        if (running_.load() || settings.inputPath.empty())
            return;
        Join();
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            SuperResResult fresh;
            fresh.status = SUPERRES_STATUS_RUNNING;
            fresh.phaseKey = "Loading image...";
            fresh.outputPath = settings.inputPath;
            result_ = fresh;
        }
        running_ = true;
        thread_ = std::thread(&SuperResJob::Run, this, settings);
    }

    void SuperResJob::Cancel()
    {
        running_ = false;
    }

    void SuperResJob::Join()
    {
        if (thread_.joinable())
            thread_.join();
    }

    bool SuperResJob::IsRunning() const
    {
        return running_.load();
    }

    void SuperResJob::Run(SuperResJob* job, SuperResSettings settings)
    {
        const std::string inPath = settings.inputPath;
        if (!job->running_.load())
        {
            job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                _T("Cancelled"), false, 0, 0, 0, 0);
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
            LOGE("superres: unsupported source format %d for %s",
                srcFormat, inPath.c_str());
            job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                _T("Unsupported source format"), false, 0, 0, 0, 0);
            job->running_ = false;
            return;
        }

        Image::Mat src = Image::ImRead(inPath);
        if (src.Empty())
        {
            job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                _T("Failed to read source image"), false, srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }
        // Trust the decoded Mat over the probed dimensions.
        srcW = src.Cols();
        srcH = src.Rows();

        if (!job->running_.load())
        {
            job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                _T("Cancelled"), false, srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }

        job->SetPhase("Converting to RGBA...");
        Image::Mat rgba = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
            errorCode, errorMessage);
        if (rgba.Empty())
        {
            job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                errorMessage.empty()
                    ? _T("Failed to convert source image") : errorMessage,
                false, srcW, srcH, 0, 0);
            job->running_ = false;
            return;
        }

        int dstW = 0, dstH = 0;
        ComputeSuperResTargetSize(srcW, srcH, dstW, dstH);

        // Anime4K needs at least a 2x target (GlScale approximate rules):
        // sources above the 1080p boundary get a bicubic fit instead.
        const bool upscalable =
            static_cast<long long>(dstW) >= static_cast<long long>(srcW) * 2 &&
            static_cast<long long>(dstH) >= static_cast<long long>(srcH) * 2;

        Image::Mat output;
        bool usedAnime4K = false;
        if (upscalable)
        {
            if (!job->running_.load())
            {
                job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                    _T("Cancelled"), false, srcW, srcH, dstW, dstH);
                job->running_ = false;
                return;
            }

            job->SetPhase("Upscaling to 4K...");
            ImageGL::GlScaleConfig config = {};
            config.struct_size = static_cast<int>(sizeof(config));
            config.enabled = 1;
            config.preset = settings.preset.c_str();
            config.chain = nullptr;
            config.backend = ImageGL::GL_GPU_BACKEND_AUTO;
            config.allow_approximate = 1;
            config.max_texture_mb = settings.maxTextureMb;
            config.debug_log = 0;
            if (ImageGL::GlScaleConfigure(&config) != 0)
            {
                job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                    ImageGL::GlScaleLastError(), false, srcW, srcH, dstW, dstH);
                job->running_ = false;
                return;
            }
            if (!ImageGL::GlScaleIsAvailable())
            {
                const char* lastError = ImageGL::GlScaleLastError();
                job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                    lastError != nullptr && *lastError != '\0'
                        ? lastError : _T("Anime4K is not available"),
                    false, srcW, srcH, dstW, dstH);
                job->running_ = false;
                return;
            }

            Image::Mat dst(dstW, dstH,
                static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
            if (dst.Empty())
            {
                job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                    _T("Failed to allocate target image"), false,
                    srcW, srcH, dstW, dstH);
                job->running_ = false;
                return;
            }

            if (ImageGL::GlScale(rgba.Data(), srcW, srcH, dst.Data(),
                dstW, dstH) != 0)
            {
                const char* lastError = ImageGL::GlScaleLastError();
                job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                    lastError != nullptr && *lastError != '\0'
                        ? lastError : _T("Anime4K upscaling failed"),
                    false, srcW, srcH, dstW, dstH);
                job->running_ = false;
                return;
            }
            output = dst;
            usedAnime4K = true;
        }
        else
        {
            if (!job->running_.load())
            {
                job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                    _T("Cancelled"), false, srcW, srcH, dstW, dstH);
                job->running_ = false;
                return;
            }

            job->SetPhase("Resizing to 4K...");
            Image::Mat scaled = ScaleRgbaBicubic(rgba, dstW, dstH);
            if (scaled.Empty())
            {
                job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                    _T("Image scaling failed"), false, srcW, srcH, dstW, dstH);
                job->running_ = false;
                return;
            }
            output = scaled;
        }

        if (!job->running_.load())
        {
            job->Finish(SUPERRES_STATUS_FAILED, std::string(),
                _T("Cancelled"), false, srcW, srcH, dstW, dstH);
            job->running_ = false;
            return;
        }

        job->SetPhase("Writing output...");
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = BuildSuperResOutputPath(inPath,
            settings.outputDir, outFormat);

        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        if (!WriteImageFile(outPath, output, outFormat, errorCode,
            errorMessage))
        {
            job->Finish(SUPERRES_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                usedAnime4K, srcW, srcH, dstW, dstH);
            LOGE("superres: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            job->running_ = false;
            return;
        }

        job->Finish(SUPERRES_STATUS_SUCCESS, outPath, std::string(),
            usedAnime4K, srcW, srcH, dstW, dstH);
        LOGI("superres: %s %dx%d -> %dx%d %s via %s", outPath.c_str(),
            srcW, srcH, dstW, dstH,
            usedAnime4K ? "anime4k" : "bicubic", settings.preset.c_str());
        job->running_ = false;
    }

} // namespace Application
