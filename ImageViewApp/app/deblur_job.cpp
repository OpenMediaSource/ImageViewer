// Single-image deblur worker for the viewer's image window.

#include "deblur_job.h"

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
    std::string BuildDeblurOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        return BuildOutputPath(inputPath, outputDir, kDeblurSuffix,
            OutputExtension(inputPath, outputFormat));
    }

    void DeblurJob::Start(const DeblurSettings& settings, Image::Mat src,
        int srcFormat)
    {
        if (IsRunning() || src.Empty())
            return;

        runSettings_ = settings;
        runSrc_ = std::move(src);
        runSrcFormat_ = srcFormat;

        JobResult fresh;
        fresh.phaseKey = "Deblurring...";
        fresh.progress = 5;
        fresh.outputPath = settings.inputPath;
        fresh.srcWidth = runSrc_.Cols();
        fresh.srcHeight = runSrc_.Rows();
        fresh.srcFormat = srcFormat;

        if (!PrepareStart(std::move(fresh)))
            return;
        Launch();
    }

    void DeblurJob::Run()
    {
        const DeblurSettings& settings = runSettings_;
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
        const std::string outPath = BuildDeblurOutputPath(settings.inputPath,
            settings.outputDir, outFormat);

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        SetPhase("Deblurring...", 25);

        // There is no CPU deblur, so every early exit below is a hard failure
        // that names the missing piece instead of writing an unprocessed file.
        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        if (!client.Initialize() || !client.HasOp(IVP_OP_DEBLUR))
        {
            const std::string& why = client.LastError();
            LOGW("deblur: plugin unavailable (%s)\n", why.c_str());
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Deblur requires the imagegl plugin"),
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        Image::Mat rgba = AllocatePluginTargetForOp(IVP_OP_DEBLUR, srcW, srcH);
        Image::Mat out = AllocatePluginTargetForOp(IVP_OP_DEBLUR, srcW, srcH);
        if (rgba.Empty() || out.Empty())
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                srcFormat, outFormat);
            return;
        }

        int convertError = IMAGE_ERROR_OK;
        std::string convertMessage;
        if (!ConvertImageMatInto(src, rgba, Format::IMAGE_FORMAT_RGBA,
                convertError, convertMessage))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                convertMessage.empty()
                    ? _T("Failed to convert source image to RGBA")
                    : convertMessage,
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        Plugins::DeblurParams params;
        params.mode = settings.mode;
        params.maxTextureMb = settings.maxTextureMb;

        std::string pluginError;
        if (!client.Deblur(rgba.Data(), srcW, srcH, out.Data(), params,
                pluginError))
        {
            LOGW("deblur: plugin failed (%s)\n", pluginError.c_str());
            Finish(JOB_STATUS_FAILED, outPath,
                pluginError.empty() ? _T("Deblur failed") : pluginError,
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
        }

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        Image::Mat deblurred;
        if (outFormat == srcFormat)
        {
            // The plugin worked on RGBA8, so the result still has to come back
            // to the source layout before it is encoded.
            if (srcFormat == Format::IMAGE_FORMAT_RGBA)
            {
                deblurred = out;
            }
            else
            {
                deblurred = ConvertImageMat(out, srcFormat, errorCode,
                    errorMessage);
            }
        }
        else
        {
            deblurred = ConvertImageMat(out, outFormat, errorCode,
                errorMessage);
        }
        if (deblurred.Empty())
        {
            Finish(JOB_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to convert deblurred image")
                    : errorMessage,
                srcW, srcH, 0, 0, srcFormat, outFormat);
            return;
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
        if (!WriteImageFile(outPath, deblurred, outFormat, errorCode,
            errorMessage))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, srcW, srcH, srcFormat, outFormat);
            LOGE("deblur: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, srcW, srcH, srcFormat, outFormat);
        LOGI("deblur: %s %dx%d mode %d -> %s", settings.inputPath.c_str(),
            srcW, srcH, settings.mode, outPath.c_str());
    }

} // namespace Application
