// Single-image Anime4K super-resolution worker.
//
// Reads the source image, converts it to RGBA, runs the public ImageGL::GlScale
// (Anime4K) pipeline into the 4K target box and writes the result file. This
// file must never call Image::ImScale — the whole point of the mode is the
// Anime4K GPU pipeline.

#include "superres_job.h"

#include "i18n.h"
#include "job_utils.h"

#include "glscale.h"
#include "imagedefines.h"
#include "imageformat.h"
#include "imageprocess.h"
#include "log.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace Application
{
    namespace
    {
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
        return BuildOutputPath(inputPath, outputDir, kSuperResSuffix,
            OutputExtension(inputPath, outputFormat));
    }

    void SuperResJob::Start()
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

    void SuperResJob::Run()
    {
        const SuperResSettings& settings = runSettings_;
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
            LOGE("superres: unsupported source format %d for %s",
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
            if (Cancelled())
            {
                Finish(JOB_STATUS_CANCELLED, std::string(),
                    _T("Cancelled"), srcW, srcH, dstW, dstH, 0, 0, false);
                return;
            }

            SetPhase("Upscaling to 4K...");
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
                Finish(JOB_STATUS_FAILED, std::string(),
                    ImageGL::GlScaleLastError(), srcW, srcH, dstW, dstH,
                    0, 0, false);
                return;
            }
            if (!ImageGL::GlScaleIsAvailable())
            {
                const char* lastError = ImageGL::GlScaleLastError();
                Finish(JOB_STATUS_FAILED, std::string(),
                    lastError != nullptr && *lastError != '\0'
                        ? lastError : _T("Anime4K is not available"),
                    srcW, srcH, dstW, dstH, 0, 0, false);
                return;
            }

            Image::Mat dst(dstW, dstH,
                static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
            if (dst.Empty())
            {
                Finish(JOB_STATUS_FAILED, std::string(),
                    _T("Failed to allocate target image"), srcW, srcH,
                    dstW, dstH, 0, 0, false);
                return;
            }

            if (ImageGL::GlScale(rgba.Data(), srcW, srcH, dst.Data(),
                dstW, dstH) != 0)
            {
                const char* lastError = ImageGL::GlScaleLastError();
                Finish(JOB_STATUS_FAILED, std::string(),
                    lastError != nullptr && *lastError != '\0'
                        ? lastError : _T("Anime4K upscaling failed"),
                    srcW, srcH, dstW, dstH, 0, 0, false);
                return;
            }
            output = dst;
            usedAnime4K = true;
        }
        else
        {
            if (Cancelled())
            {
                Finish(JOB_STATUS_CANCELLED, std::string(),
                    _T("Cancelled"), srcW, srcH, dstW, dstH, 0, 0, false);
                return;
            }

            SetPhase("Resizing to 4K...");
            Image::Mat scaled = ScaleRgbaBicubic(rgba, dstW, dstH);
            if (scaled.Empty())
            {
                Finish(JOB_STATUS_FAILED, std::string(),
                    _T("Image scaling failed"), srcW, srcH, dstW, dstH,
                    0, 0, false);
                return;
            }
            output = scaled;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, 0, 0, false);
            return;
        }

        SetPhase("Writing output...");
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = BuildSuperResOutputPath(inPath,
            settings.outputDir, outFormat);

        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        if (!WriteImageFile(outPath, output, outFormat, errorCode,
            errorMessage))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, dstW, dstH, 0, 0, usedAnime4K);
            LOGE("superres: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, dstW, dstH, 0, 0, usedAnime4K);
        LOGI("superres: %s %dx%d -> %dx%d %s via %s", outPath.c_str(),
            srcW, srcH, dstW, dstH,
            usedAnime4K ? "anime4k" : "bicubic", settings.preset.c_str());
    }

} // namespace Application
