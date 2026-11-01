// Single-image scale worker for the viewer's image window.

#include "scale_job.h"

#include "image_job.h"
#include "i18n.h"

#include "glscale.h"
#include "imagedefines.h"
#include "imageformat.h"
#include "imageprocess.h"
#include "imageutils.h"
#include "log.h"

#include <algorithm>
#include <exception>

namespace Application
{
    namespace
    {
        // Restores the global Anime4K configuration (disabled by default) so
        // other GPU paths are unaffected after the job finishes.
        struct GlScaleConfigGuard
        {
            ~GlScaleConfigGuard()
            {
                ImageGL::GlScaleResetConfig();
            }
        };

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

    std::string BuildImageScaleOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat, int factor)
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
            PathStem(inputPath) + "_x" + std::to_string(factor)
                + "." + extension);
    }

    ScaleResult ScaleJob::SnapshotResult()
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        ScaleResult copy = result_;
        if (running_.load())
            copy.status = SCALE_STATUS_RUNNING;
        return copy;
    }

    void ScaleJob::SetPhase(const std::string& key, int progress)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.phaseKey = key;
        result_.progress = progress;
    }

    void ScaleJob::Finish(ScaleStatus status, std::string outputPath,
        std::string errorMessage, int srcW, int srcH, int dstW, int dstH,
        int srcFormat, int dstFormat, bool usedGpu)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.status = status;
        result_.outputPath = std::move(outputPath);
        result_.errorMessage = std::move(errorMessage);
        result_.phaseKey.clear();
        result_.progress = status == SCALE_STATUS_SUCCESS ? 100 : 0;
        result_.srcWidth = srcW;
        result_.srcHeight = srcH;
        result_.dstWidth = dstW;
        result_.dstHeight = dstH;
        result_.srcFormat = srcFormat;
        result_.dstFormat = dstFormat;
        result_.usedGpu = usedGpu;
    }

    void ScaleJob::Start(const ScaleSettings& settings, Image::Mat src,
        int srcFormat)
    {
        if (running_.load() || src.Empty())
            return;
        Join();
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            ScaleResult fresh;
            fresh.status = SCALE_STATUS_RUNNING;
            fresh.phaseKey = "Scaling...";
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
        thread_ = std::thread(&ScaleJob::Run, this, settings, src,
            srcFormat);
    }

    void ScaleJob::Cancel()
    {
        cancel_ = true;
    }

    void ScaleJob::Join()
    {
        if (thread_.joinable())
            thread_.join();
    }

    bool ScaleJob::IsRunning() const
    {
        return running_.load();
    }

    bool ScaleJob::Poll(ScaleResult& out)
    {
        if (!completed_.exchange(false))
            return false;
        Join();
        out = SnapshotResult();
        return true;
    }

    void ScaleJob::Run(ScaleJob* job, ScaleSettings settings,
        Image::Mat src, int srcFormat)
    {
        GlScaleConfigGuard configGuard;

        if (src.Empty() || srcFormat == 0)
        {
            job->Finish(SCALE_STATUS_FAILED, std::string(),
                _T("Source image is not available"), 0, 0, 0, 0, srcFormat, 0,
                false);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        const int srcW = src.Cols();
        const int srcH = src.Rows();
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = BuildImageScaleOutputPath(
            settings.inputPath, settings.outputDir, outFormat,
            settings.factor);

        if (job->cancel_.load())
        {
            job->Finish(SCALE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, outFormat,
                false);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->SetPhase("Converting to RGBA...", 20);
        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        Image::Mat rgba = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
            errorCode, errorMessage);
        if (rgba.Empty())
        {
            job->Finish(SCALE_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to convert source image") : errorMessage,
                srcW, srcH, 0, 0, srcFormat, outFormat, false);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        const long long dstW64 = static_cast<long long>(srcW)
            * settings.factor;
        const long long dstH64 = static_cast<long long>(srcH)
            * settings.factor;
        if (dstW64 > kMaxScaleDimension || dstH64 > kMaxScaleDimension)
        {
            job->Finish(SCALE_STATUS_FAILED, outPath,
                _T("Output size exceeds the limit"), srcW, srcH, 0, 0,
                srcFormat, outFormat, false);
            job->running_ = false;
            job->completed_ = true;
            return;
        }
        const int dstW = static_cast<int>(dstW64);
        const int dstH = static_cast<int>(dstH64);

        Image::Mat output;
        bool usedGpu = false;
        if (job->cancel_.load())
        {
            job->Finish(SCALE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, srcFormat,
                outFormat, false);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->SetPhase("Scaling...", 45);
        ImageGL::GlScaleConfig config = {};
        config.struct_size = static_cast<int>(sizeof(config));
        config.enabled = 1;
        config.preset = kScalePresetNames[std::min(std::max(
            settings.presetIndex, 0), kScalePresetCount - 1)];
        config.chain = nullptr;
        config.backend = ImageGL::GL_GPU_BACKEND_AUTO;
        config.allow_approximate = 0;
        config.max_texture_mb = 0;
        config.debug_log = 0;
        if (ImageGL::GlScaleConfigure(&config) == 0
            && ImageGL::GlScaleIsAvailable())
        {
            Image::Mat dst(dstW, dstH,
                static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
            if (!dst.Empty()
                && ImageGL::GlScale(rgba.Data(), srcW, srcH, dst.Data(),
                    dstW, dstH) == 0)
            {
                output = dst;
                usedGpu = true;
            }
            else
            {
                LOGE("scale: GlScale failed for %s, falling back to CPU",
                    outPath.c_str());
            }
        }
        if (output.Empty())
        {
            output = ScaleRgbaBicubic(rgba, dstW, dstH);
            usedGpu = false;
        }
        if (output.Empty())
        {
            job->Finish(SCALE_STATUS_FAILED, outPath,
                _T("Image scaling failed"), srcW, srcH, dstW, dstH,
                srcFormat, outFormat, false);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        if (job->cancel_.load())
        {
            job->Finish(SCALE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, srcFormat,
                outFormat, usedGpu);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        Image::Mat finalOutput = output;
        if (outFormat != Format::IMAGE_FORMAT_RGBA)
        {
            job->SetPhase("Converting output...", 75);
            finalOutput = ConvertImageMat(output, outFormat, errorCode,
                errorMessage);
            if (finalOutput.Empty())
            {
                job->Finish(SCALE_STATUS_FAILED, outPath,
                    errorMessage.empty()
                        ? _T("Failed to convert scaled image")
                        : errorMessage,
                    srcW, srcH, dstW, dstH, srcFormat, outFormat, usedGpu);
                job->running_ = false;
                job->completed_ = true;
                return;
            }
        }

        if (job->cancel_.load())
        {
            job->Finish(SCALE_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, srcFormat,
                outFormat, usedGpu);
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->SetPhase("Writing output...", 90);
        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        if (!WriteImageFile(outPath, finalOutput, outFormat, errorCode,
            errorMessage))
        {
            job->Finish(SCALE_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, dstW, dstH, srcFormat, outFormat, usedGpu);
            LOGE("scale: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            job->running_ = false;
            job->completed_ = true;
            return;
        }

        job->Finish(SCALE_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, dstW, dstH, srcFormat, outFormat, usedGpu);
        LOGI("scale: %s %dx%d x%d (%s) -> %s",
            settings.inputPath.c_str(), srcW, srcH, settings.factor,
            usedGpu ? "gpu" : "cpu", outPath.c_str());
        job->running_ = false;
        job->completed_ = true;
    }

} // namespace Application
