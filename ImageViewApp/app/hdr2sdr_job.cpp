#include "hdr2sdr_job.h"

#include "image_job.h"
#include "i18n.h"
#include "job_utils.h"

#include "imageplugin_client.h"
#include "imagehdr.h"
#include "imagedefines.h"
#include "log.h"

#include <utility>

namespace Application
{
    std::string BuildHdr2SdrOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat)
    {
        std::string extension = FormatExtension(outputFormat);
        if (extension.empty())
            extension = "png";
        return BuildOutputPath(inputPath, outputDir, kHdr2SdrSuffix,
            extension);
    }

    void Hdr2SdrJob::Start()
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

    void Hdr2SdrJob::Run()
    {
        const Hdr2SdrSettings& settings = runSettings_;
        const std::string inPath = settings.inputPath;

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), 0, 0, 0, 0, 0, 0, false, 0.0f);
            return;
        }

        int srcW = 0;
        int srcH = 0;
        int channels = 0;
        int srcFormat = Format::IMAGE_FORMAT_NONE;
        unsigned long fileSize = 0;
        if (Image::ImProbe(inPath, srcW, srcH, channels, srcFormat,
            fileSize) != 0)
        {
            srcFormat = Format::IMAGE_FORMAT_NONE;
        }

        SetPhase("Loading image...");
        ImageHdr::Hdr2SdrSource source;
        const int readResult =
            ImageHdr::ReadHdr2SdrSource(inPath, source);
        if (readResult != IMAGE_ERROR_OK || !source.Valid())
        {
            const char* lastError = ImageHdr::LastHdr2SdrSourceError();
            std::string message = lastError != nullptr && *lastError != '\0'
                ? lastError : _T("Failed to read HDR source image");
            LOGE("hdr2sdr: raw HDR read failed for %s (%s)", inPath.c_str(),
                message.c_str());
            Finish(JOB_STATUS_FAILED, std::string(), std::move(message),
                srcW, srcH, 0, 0, srcFormat, 0, false, 0.0f);
            return;
        }

        srcW = source.width;
        srcH = source.height;

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, 0, false,
                0.0f);
            return;
        }

        SetPhase("Converting to SDR...");
        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        if (!client.Initialize() || !client.HasOp(IVP_OP_HDR2SDR))
        {
            const std::string& lastError = client.LastError();
            Finish(JOB_STATUS_FAILED, std::string(),
                lastError.empty()
                    ? _T("HDR to SDR conversion is not available") : lastError,
                srcW, srcH, 0, 0, srcFormat, 0, false, 0.0f);
            return;
        }

        Plugins::Hdr2SdrParams params;
        params.op = settings.tonemapOperator >= 0 &&
            settings.tonemapOperator <= 2 ? settings.tonemapOperator
                : IVP_HDR2SDR_OP_BT2390;
        params.variant = source.IsLinear()
            ? IVP_HDR2SDR_VARIANT_RADIANCE : IVP_HDR2SDR_VARIANT_UINT16;
        params.transfer = source.transfer == ImageHdr::TRANSFER_HLG
            ? IVP_HDR2SDR_TRANSFER_HLG : IVP_HDR2SDR_TRANSFER_PQ;
        params.bitsPerChannel = source.bitsPerChannel;
        params.bt2020Primaries = source.bt2020Primaries;
        params.dstChannels = 4;
        params.targetNits = settings.targetNits;
        if (params.targetNits < 1.0f)
            params.targetNits = 1.0f;
        if (params.targetNits > 10000.0f)
            params.targetNits = 10000.0f;
        params.sourcePeakNits = settings.sourcePeakNits;
        if (params.sourcePeakNits < 0.0f)
            params.sourcePeakNits = 0.0f;
        if (params.sourcePeakNits == 0.0f && source.sourcePeakNits > 0.0f)
            params.sourcePeakNits = source.sourcePeakNits;
        params.exposure = settings.exposure;
        params.srcChannels = source.channels;
        // The Radiance entry point has no stride argument, so its samples must
        // stay compact; ReadHdr2SdrSource already produces compact planes.
        params.srcStride = source.IsLinear() ? 0 : source.stride;

        const void* samples = source.IsLinear()
            ? static_cast<const void*>(source.samplesFloat.data())
            : static_cast<const void*>(source.samples16.data());
        const size_t sampleBytes = source.IsLinear()
            ? source.samplesFloat.size() * sizeof(float)
            : source.samples16.size() * sizeof(uint16_t);

        // RGBA target, arena-backed when the sandbox exposes one: the plugin
        // writes the tone-mapped pixels in place and no copy follows.
        Image::Mat output = AllocatePluginTargetForOp(IVP_OP_HDR2SDR, srcW, srcH);
        if (output.Empty())
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                srcFormat, 0, false, 0.0f);
            return;
        }
        const size_t outSize = static_cast<size_t>(srcW) *
            static_cast<size_t>(srcH) * 4u;

        std::string pluginError;
        if (!client.Hdr2Sdr(samples, sampleBytes, srcW, srcH, params,
                output.Data(), outSize, pluginError))
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                pluginError.empty()
                    ? _T("HDR to SDR conversion failed") : pluginError,
                srcW, srcH, 0, 0, srcFormat, 0, false, 0.0f);
            LOGE("hdr2sdr: plugin tone map failed for %s (%s)",
                inPath.c_str(), pluginError.c_str());
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, srcFormat, 0, false,
                0.0f);
            return;
        }

        SetPhase("Writing output...");
        const std::string outPath = BuildHdr2SdrOutputPath(inPath,
            settings.outputDir, settings.outputFormat);

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        if (!WriteImageFile(outPath, output, settings.outputFormat,
            errorCode, errorMessage))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, srcW, srcH, srcFormat, settings.outputFormat,
                false, params.sourcePeakNits);
            LOGE("hdr2sdr: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, srcW, srcH, srcFormat, settings.outputFormat,
            false, params.sourcePeakNits);
        LOGI("hdr2sdr: %s %dx%d peak %.0f nits", outPath.c_str(),
            srcW, srcH, params.sourcePeakNits);
    }

} // namespace Application
