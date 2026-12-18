// Single-image denoise worker for the viewer's image window.

#include "denoise_job.h"

#include "image_job.h"
#include "i18n.h"
#include "job_utils.h"

#include "imageplugin_client.h"

#include "imageformat.h"
#include "imagedefines.h"
#include "log.h"

#include <utility>

namespace Application
{
    std::string BuildDenoiseOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        return BuildOutputPath(inputPath, outputDir, kDenoiseSuffix,
            OutputExtension(inputPath, outputFormat));
    }

    void DenoiseJob::Start(const DenoiseSettings& settings, Image::Mat src,
        int srcFormat)
    {
        if (IsRunning() || src.Empty())
            return;

        runSettings_ = settings;
        runSrc_ = std::move(src);
        runSrcFormat_ = srcFormat;

        JobResult fresh;
        fresh.phaseKey = "Denoising...";
        fresh.progress = 5;
        fresh.outputPath = settings.inputPath;
        fresh.srcWidth = runSrc_.Cols();
        fresh.srcHeight = runSrc_.Rows();
        fresh.srcFormat = srcFormat;

        if (!PrepareStart(std::move(fresh)))
            return;
        Launch();
    }

    void DenoiseJob::Run()
    {
        const DenoiseSettings& settings = runSettings_;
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
        const std::string outPath = BuildDenoiseOutputPath(settings.inputPath,
            settings.outputDir, outFormat);

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        SetPhase("Denoising...", 25);
        Image::Mat denoised;
        bool gpuDone = false;

        if (settings.algorithm >= DENOISE_ALGO_GPU_MEAN)
        {
            Plugins::ImagePluginClient& client =
                Plugins::GetImagePluginClient();
            if (!client.Initialize() || !client.HasOp(IVP_OP_DENOISE))
            {
                LOGW("denoise: plugin unavailable (%s), using cpu filter\n",
                    client.LastError().c_str());
            }
            else
            {
                // The plugin's bilateral denoise is RGBA8 in/out at the same
                // size, so both ends stay arena-backed when possible.
                Image::Mat rgba = AllocatePluginTargetForOp(IVP_OP_DENOISE, srcW, srcH);
                Image::Mat out = AllocatePluginTargetForOp(IVP_OP_DENOISE, srcW, srcH);
                int convertError = IMAGE_ERROR_OK;
                std::string convertMessage;
                if (rgba.Empty() || out.Empty() ||
                    !ConvertImageMatInto(src, rgba, Format::IMAGE_FORMAT_RGBA,
                        convertError, convertMessage))
                {
                    LOGW("denoise: rgba conversion failed (%s)\n",
                        convertMessage.c_str());
                }
                else
                {
                    Plugins::DenoiseParams params;
                    params.mode =
                        settings.algorithm == DENOISE_ALGO_GPU_MEDIAN
                            ? IVP_DENOISE_BILATERAL_MEDIAN
                            : (settings.algorithm == DENOISE_ALGO_GPU_MODE
                                ? IVP_DENOISE_BILATERAL_MODE
                                : IVP_DENOISE_BILATERAL_MEAN);
                    params.maxTextureMb = settings.maxTextureMb;

                    std::string pluginError;
                    if (!client.Denoise(rgba.Data(), srcW, srcH, out.Data(),
                            params, pluginError))
                    {
                        LOGW("denoise: plugin failed (%s), using cpu filter\n",
                            pluginError.c_str());
                    }
                    else if (srcFormat == Format::IMAGE_FORMAT_RGBA)
                    {
                        denoised = out;
                        gpuDone = true;
                    }
                    else
                    {
                        int backError = IMAGE_ERROR_OK;
                        std::string backMessage;
                        Image::Mat back = ConvertImageMat(out, srcFormat,
                            backError, backMessage);
                        if (!back.Empty())
                        {
                            denoised = back;
                            gpuDone = true;
                        }
                        else
                        {
                            LOGW("denoise: output conversion failed (%s)\n",
                                backMessage.c_str());
                        }
                    }
                }
            }
        }

        if (!gpuDone)
        {
            denoised = Image::Mat(srcW, srcH,
                static_cast<Format::ImgFormat>(srcFormat));
            if (denoised.Empty())
            {
                Finish(JOB_STATUS_FAILED, std::string(),
                    _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                    srcFormat, outFormat);
                return;
            }

            // GPU choices that had to fall back use the plain average filter:
            // it is the cheapest CPU substitute for a bilateral pass.
            const int cpuAlgorithm =
                settings.algorithm >= DENOISE_ALGO_GPU_MEAN
                    ? DENOISE_ALGO_AVERAGE : settings.algorithm;
            if (Image::ImDenoise(srcW, srcH, srcFormat, src.Data(),
                denoised.Data(), cpuAlgorithm) != 0)
            {
                Finish(JOB_STATUS_FAILED, outPath,
                    _T("Denoise failed"), srcW, srcH, srcW, srcH,
                    srcFormat, outFormat);
                LOGE("denoise: ImDenoise failed for %s", outPath.c_str());
                return;
            }
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, srcW, srcH,
                srcFormat, outFormat);
            return;
        }

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        Image::Mat output = denoised;
        if (outFormat != srcFormat)
        {
            SetPhase("Converting output...", 65);
            output = ConvertImageMat(denoised, outFormat, errorCode,
                errorMessage);
            if (output.Empty())
            {
                Finish(JOB_STATUS_FAILED, outPath,
                    errorMessage.empty()
                        ? _T("Failed to convert denoised image")
                        : errorMessage,
                    srcW, srcH, srcW, srcH, srcFormat, outFormat);
                return;
            }
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, srcW, srcH,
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
                srcW, srcH, srcW, srcH, srcFormat, outFormat);
            LOGE("denoise: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, srcW, srcH, srcFormat, outFormat);
        LOGI("denoise: %s %dx%d algo %d -> %s", settings.inputPath.c_str(),
            srcW, srcH, settings.algorithm, outPath.c_str());
    }

} // namespace Application
