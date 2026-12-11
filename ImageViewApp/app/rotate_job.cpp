// Single-image rotate worker for the viewer's image window.

#include "rotate_job.h"

#include "image_job.h"
#include "i18n.h"
#include "job_utils.h"

#include "imageformat.h"
#include "imagedefines.h"
#include "imageprocess.h"
#include "log.h"

#include <cmath>
#include <utility>

namespace Application
{
    float NormalizeRotateAngle(float angleDegrees)
    {
        float angle = std::fmod(angleDegrees, 360.0f);
        if (angle < 0.0f)
            angle += 360.0f;
        return angle;
    }

    bool IsRotateRightAngle(float angleDegrees)
    {
        const float angle = NormalizeRotateAngle(angleDegrees);
        // Compare against the same rounding the CPU kernel applies.
        const int rounded = static_cast<int>(std::lround(angle));
        return rounded == 0 || rounded == 90 || rounded == 180
            || rounded == 270;
    }

    void ComputeRotateOutputSize(int srcWidth, int srcHeight,
        float angleDegrees, int& dstWidth, int& dstHeight)
    {
        if (IsRotateRightAngle(angleDegrees))
        {
            const int angle = static_cast<int>(
                std::lround(NormalizeRotateAngle(angleDegrees)));
            if (angle == 90 || angle == 270)
            {
                dstWidth = srcHeight;
                dstHeight = srcWidth;
            }
            else
            {
                dstWidth = srcWidth;
                dstHeight = srcHeight;
            }
        }
        else
        {
            dstWidth = srcWidth;
            dstHeight = srcHeight;
        }
    }

    std::string BuildRotateOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        return BuildOutputPath(inputPath, outputDir, kRotateSuffix,
            OutputExtension(inputPath, outputFormat));
    }

    void RotateJob::Start(const RotateSettings& settings, Image::Mat src,
        int srcFormat)
    {
        if (IsRunning() || src.Empty())
            return;

        runSettings_ = settings;
        runSrc_ = std::move(src);
        runSrcFormat_ = srcFormat;

        JobResult fresh;
        fresh.phaseKey = "Rotating...";
        fresh.progress = 5;
        fresh.outputPath = settings.inputPath;
        fresh.srcWidth = runSrc_.Cols();
        fresh.srcHeight = runSrc_.Rows();
        fresh.srcFormat = srcFormat;

        if (!PrepareStart(std::move(fresh)))
            return;
        Launch();
    }

    void RotateJob::Run()
    {
        const RotateSettings& settings = runSettings_;
        Image::Mat& src = runSrc_;
        const int srcFormat = runSrcFormat_;

        if (src.Empty() || srcFormat == 0)
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Source image is not available"), 0, 0, 0, 0, srcFormat, 0);
            return;
        }

        const int srcW = src.Cols();
        const int srcH = src.Rows();
        const float angle = NormalizeRotateAngle(settings.angleDegrees);
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = BuildRotateOutputPath(settings.inputPath,
            settings.outputDir, outFormat);

        int dstW = 0;
        int dstH = 0;
        ComputeRotateOutputSize(srcW, srcH, angle, dstW, dstH);

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        // RotateImage samples and writes per pixel, so run it on RGBA8 and
        // convert back afterwards; every Mat the viewer holds converts to
        // RGBA losslessly at 8-bit.
        SetPhase("Converting input...", 15);
        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        Image::Mat rgbaSrc;
        if (srcFormat == Format::IMAGE_FORMAT_RGBA)
        {
            rgbaSrc = src;
        }
        else
        {
            rgbaSrc = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
                errorCode, errorMessage);
            if (rgbaSrc.Empty())
            {
                Finish(JOB_STATUS_FAILED, outPath,
                    errorMessage.empty()
                        ? _T("Failed to prepare the source image")
                        : errorMessage,
                    srcW, srcH, 0, 0, srcFormat, outFormat);
                LOGE("rotate: rgba conversion failed for %s (%d %s)",
                    settings.inputPath.c_str(), errorCode,
                    errorMessage.c_str());
                return;
            }
        }

        SetPhase("Rotating...", 40);
        Image::Mat rotated(dstW, dstH,
            static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
        if (rotated.Empty())
        {
            Finish(JOB_STATUS_FAILED, outPath,
                _T("Failed to allocate target image"), srcW, srcH, dstW, dstH,
                srcFormat, outFormat);
            return;
        }

        ImageProcess::ImageBufferView srcView;
        srcView.data = rgbaSrc.Data();
        srcView.width = srcW;
        srcView.height = srcH;
        srcView.format = Format::IMAGE_FORMAT_RGBA;

        ImageProcess::ImageBufferView dstView;
        dstView.data = rotated.Data();
        dstView.width = dstW;
        dstView.height = dstH;
        dstView.format = Format::IMAGE_FORMAT_RGBA;

        ImageProcess::RotateOptions options;
        options.angleDegrees = angle;
        switch (settings.interpolation)
        {
            case ROTATE_INTERP_BILINEAR:
                options.interpolation = ImageProcess::Interpolation::Bilinear;
                break;
            case ROTATE_INTERP_BICUBIC:
                options.interpolation = ImageProcess::Interpolation::Bicubic;
                break;
            default:
                options.interpolation = ImageProcess::Interpolation::Nearest;
                break;
        }
        // Custom angles leave the corners of the canvas uncovered; fill them
        // with black. Right angles never sample outside the source, so the
        // border mode is irrelevant for them.
        options.borderMode = ImageProcess::BorderMode::Constant;
        options.fillValue = 0;

        if (ImageProcess::RotateImage(srcView, dstView, options) != 0)
        {
            Finish(JOB_STATUS_FAILED, outPath, _T("Rotate failed"),
                srcW, srcH, dstW, dstH, srcFormat, outFormat);
            LOGE("rotate: RotateImage failed for %s", outPath.c_str());
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH,
                srcFormat, outFormat);
            return;
        }

        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        Image::Mat output = rotated;
        if (outFormat != Format::IMAGE_FORMAT_RGBA)
        {
            SetPhase("Converting output...", 65);
            output = ConvertImageMat(rotated, outFormat, errorCode,
                errorMessage);
            if (output.Empty())
            {
                Finish(JOB_STATUS_FAILED, outPath,
                    errorMessage.empty()
                        ? _T("Failed to convert rotated image") : errorMessage,
                    srcW, srcH, dstW, dstH, srcFormat, outFormat);
                return;
            }
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH,
                srcFormat, outFormat);
            return;
        }

        SetPhase("Writing output...", 85);
        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        if (!WriteImageFile(outPath, output, outFormat, errorCode,
            errorMessage))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, dstW, dstH, srcFormat, outFormat);
            LOGE("rotate: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, dstW, dstH, srcFormat, outFormat);
        LOGI("rotate: %s %dx%d angle %.1f -> %s (%dx%d)",
            settings.inputPath.c_str(), srcW, srcH, angle, outPath.c_str(),
            dstW, dstH);
    }

} // namespace Application
