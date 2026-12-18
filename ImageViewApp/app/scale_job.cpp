// Single-image scale worker for the viewer's image window.

#include "scale_job.h"

#include "image_job.h"
#include "i18n.h"
#include "job_utils.h"

#include "imageplugin_client.h"

#include "imagedefines.h"
#include "imageformat.h"
#include "log.h"

#include <utility>

namespace Application
{
    namespace
    {
        const ScaleFactor* FindScaleFactor(int factorNum, int factorDen)
        {
            for (int i = 0; i < kScaleFactorCount; ++i)
            {
                if (kScaleFactors[i].num == factorNum
                    && kScaleFactors[i].den == factorDen)
                {
                    return &kScaleFactors[i];
                }
            }
            return nullptr;
        }

        std::string ResolveScaleOutputPath(const ScaleSettings& settings,
            int srcFormat)
        {
            if (!settings.outputPath.empty())
                return settings.outputPath;

            const int outFormat = settings.outputFormat != 0
                ? settings.outputFormat : srcFormat;
            const ScaleFactor* factor =
                FindScaleFactor(settings.factorNum, settings.factorDen);
            const char* suffix = factor != nullptr ? factor->suffix : "_scaled";
            return BuildImageScaleOutputPath(settings.inputPath,
                settings.outputDir, outFormat, suffix);
        }
    }

    bool ComputeScaleTargetSize(int srcWidth, int srcHeight,
        int factorNum, int factorDen, int& dstWidth, int& dstHeight)
    {
        dstWidth = 0;
        dstHeight = 0;
        if (srcWidth <= 0 || srcHeight <= 0
            || factorNum <= 0 || factorDen <= 0)
            return false;

        const long long dstW64 = (static_cast<long long>(srcWidth)
            * factorNum + factorDen / 2) / factorDen;
        const long long dstH64 = (static_cast<long long>(srcHeight)
            * factorNum + factorDen / 2) / factorDen;
        if (dstW64 > kMaxScaleDimension || dstH64 > kMaxScaleDimension)
            return false;

        dstWidth = static_cast<int>(dstW64 > 1 ? dstW64 : 1);
        dstHeight = static_cast<int>(dstH64 > 1 ? dstH64 : 1);
        return true;
    }

    void ScaleJob::Start(const ScaleSettings& settings, Image::Mat src,
        int srcFormat)
    {
        if (IsRunning() || src.Empty())
            return;

        runSettings_ = settings;
        runSrc_ = std::move(src);
        runSrcFormat_ = srcFormat;

        JobResult fresh;
        fresh.phaseKey = "Scaling...";
        fresh.progress = 5;
        fresh.outputPath = ResolveScaleOutputPath(settings, srcFormat);
        fresh.srcWidth = runSrc_.Cols();
        fresh.srcHeight = runSrc_.Rows();
        fresh.srcFormat = srcFormat;

        if (!PrepareStart(std::move(fresh)))
            return;
        Launch();
    }

    void ScaleJob::Run()
    {
        const ScaleSettings& settings = runSettings_;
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
        const int outFormat = settings.outputFormat != 0
            ? settings.outputFormat : srcFormat;
        const std::string outPath = ResolveScaleOutputPath(settings, srcFormat);

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        SetPhase("Converting to RGBA...", 20);
        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        // Arena-backed when possible: the plugin reads the RGBA pixels where
        // they already are instead of through the pipe.
        Image::Mat rgba = AllocatePluginTargetForOp(IVP_OP_SCALE, srcW, srcH);
        if (rgba.Empty() ||
            !ConvertImageMatInto(src, rgba, Format::IMAGE_FORMAT_RGBA,
                errorCode, errorMessage))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to convert source image") : errorMessage,
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        int dstW = 0;
        int dstH = 0;
        if (!ComputeScaleTargetSize(srcW, srcH, settings.factorNum,
            settings.factorDen, dstW, dstH))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                _T("Output size exceeds the limit"), srcW, srcH, 0, 0,
                srcFormat, outFormat);
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, srcFormat,
                outFormat);
            return;
        }

        // 2x/4x upscales prefer Anime4K; everything else (downscales, an
        // unavailable plugin, a failed invoke) uses CPU bicubic.
        SetPhase("Scaling...", 45);
        Image::Mat output;
        bool usedAnime4K = false;
        const bool gpuCandidate = settings.useGpu && settings.factorDen == 1 &&
            (settings.factorNum == 2 || settings.factorNum == 4);
        if (gpuCandidate)
        {
            Plugins::ImagePluginClient& client =
                Plugins::GetImagePluginClient();
            if (client.Available() && client.HasOp(IVP_OP_SCALE))
            {
                Image::Mat dst = AllocatePluginTargetForOp(IVP_OP_SCALE, dstW, dstH);
                if (!dst.Empty())
                {
                    Plugins::ScaleParams params;
                    params.preset = settings.preset;
                    params.allowApproximate = true;
                    params.maxTextureMb = settings.maxTextureMb;
                    std::string pluginError;
                    if (client.Scale(rgba.Data(), srcW, srcH, dst.Data(),
                            dstW, dstH, params, pluginError))
                    {
                        output = dst;
                        usedAnime4K = true;
                    }
                    else
                    {
                        LOGW("scale: plugin failed (%s), using cpu bicubic\n",
                            pluginError.c_str());
                    }
                }
            }
        }

        if (output.Empty())
        {
            output = Image::Mat(dstW, dstH,
                static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
            if (output.Empty()
                || Image::ImScale(srcW, srcH, rgba.Data(), dstW, dstH,
                    Format::IMAGE_FORMAT_RGBA, output.Data()) != 0)
            {
                output = Image::Mat();
            }
        }
        if (output.Empty())
        {
            Finish(JOB_STATUS_FAILED, outPath,
                _T("Image scaling failed"), srcW, srcH, dstW, dstH,
                srcFormat, outFormat);
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, srcFormat,
                outFormat);
            return;
        }

        Image::Mat finalOutput = output;
        if (outFormat != Format::IMAGE_FORMAT_RGBA)
        {
            SetPhase("Converting output...", 75);
            finalOutput = ConvertImageMat(output, outFormat, errorCode,
                errorMessage);
            if (finalOutput.Empty())
            {
                Finish(JOB_STATUS_FAILED, outPath,
                    errorMessage.empty()
                        ? _T("Failed to convert scaled image")
                        : errorMessage,
                    srcW, srcH, dstW, dstH, srcFormat, outFormat);
                return;
            }
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, dstW, dstH, srcFormat,
                outFormat);
            return;
        }

        SetPhase("Writing output...", 90);
        errorCode = IMAGE_ERROR_OK;
        errorMessage.clear();
        if (!WriteImageFile(outPath, finalOutput, outFormat, errorCode,
            errorMessage))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, dstW, dstH, srcFormat, outFormat);
            LOGE("scale: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, dstW, dstH, srcFormat, outFormat, usedAnime4K);
        LOGI("scale: %s %dx%d x%d/%d -> %s",
            settings.inputPath.c_str(), srcW, srcH, settings.factorNum,
            settings.factorDen, outPath.c_str());
    }

} // namespace Application
