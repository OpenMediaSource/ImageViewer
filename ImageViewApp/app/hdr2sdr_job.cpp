#include "hdr2sdr_job.h"

#include "image_job.h"
#include "i18n.h"
#include "job_utils.h"

#include "glhdr2sdr.h"
#include "imagehdr.h"
#include "imagedefines.h"
#include "log.h"

#include <cstring>
#include <utility>
#include <vector>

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
        ImageGL::GlHdr2SdrConfig config = {};
        config.struct_size = static_cast<int>(sizeof(config));
        config.enabled = 1;
        config.op = static_cast<ImageGL::GlHdr2SdrOperator>(
            settings.tonemapOperator >= 0 && settings.tonemapOperator <= 2
                ? settings.tonemapOperator : 0);
        config.target_nits = settings.targetNits;
        if (config.target_nits < 1.0f)
            config.target_nits = 1.0f;
        if (config.target_nits > 10000.0f)
            config.target_nits = 10000.0f;
        config.source_peak_nits = settings.sourcePeakNits;
        if (config.source_peak_nits < 0.0f)
            config.source_peak_nits = 0.0f;
        if (config.source_peak_nits == 0.0f && source.sourcePeakNits > 0.0f)
            config.source_peak_nits = source.sourcePeakNits;
        config.exposure = settings.exposure;

        if (ImageGL::GlHdr2SdrConfigure(&config) != 0)
        {
            const char* lastError = ImageGL::GlHdr2SdrLastError();
            Finish(JOB_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("HDR to SDR conversion is not available"),
                srcW, srcH, 0, 0, srcFormat, 0, false, 0.0f);
            return;
        }
        if (!ImageGL::GlHdr2SdrIsAvailable())
        {
            const char* lastError = ImageGL::GlHdr2SdrLastError();
            Finish(JOB_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("HDR to SDR conversion is not available"),
                srcW, srcH, 0, 0, srcFormat, 0, false, 0.0f);
            return;
        }

        const size_t outSize =
            ImageGL::GlHdr2SdrOutputSize(srcW, srcH, 4);
        if (outSize == 0)
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                srcFormat, 0, false, 0.0f);
            return;
        }

        std::vector<unsigned char> sdr(outSize);
        int toneResult = 0;
        if (source.IsLinear())
        {
            toneResult = ImageGL::GlToneMapRadiance2Sdr(
                source.samplesFloat.data(), srcW, srcH,
                source.channels, sdr.data(), 4);
        }
        else
        {
            const ImageGL::GlHdr2SdrTransfer transfer =
                source.transfer == ImageHdr::TRANSFER_HLG
                    ? ImageGL::GL_HDR2SDR_TRANSFER_HLG
                    : ImageGL::GL_HDR2SDR_TRANSFER_PQ;
            toneResult = ImageGL::GlToneMapHdr2Sdr(
                source.samples16.data(), srcW, srcH, source.channels,
                source.stride, source.bitsPerChannel,
                source.bt2020Primaries, transfer, sdr.data(), 4);
        }

        if (toneResult != 0)
        {
            const char* lastError = ImageGL::GlHdr2SdrLastError();
            Finish(JOB_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("HDR to SDR conversion failed"),
                srcW, srcH, 0, 0, srcFormat, 0, false, 0.0f);
            LOGE("hdr2sdr: tone mapping failed for %s (%s)",
                inPath.c_str(), ImageGL::GlHdr2SdrLastError());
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

        Image::Mat output(srcW, srcH,
            static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));
        if (output.Empty() ||
            static_cast<size_t>(output.Total()) * output.ElemSize() < outSize)
        {
            Finish(JOB_STATUS_FAILED, outPath,
                _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                srcFormat, 0, false, 0.0f);
            return;
        }
        std::memcpy(output.Data(), sdr.data(), outSize);

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        if (!WriteImageFile(outPath, output, settings.outputFormat,
            errorCode, errorMessage))
        {
            Finish(JOB_STATUS_FAILED, outPath,
                errorMessage.empty()
                    ? _T("Failed to write output image") : errorMessage,
                srcW, srcH, srcW, srcH, srcFormat, settings.outputFormat,
                false, config.source_peak_nits);
            LOGE("hdr2sdr: write failed %s (%d %s)", outPath.c_str(),
                errorCode, errorMessage.c_str());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, srcW, srcH, srcFormat, settings.outputFormat,
            false, config.source_peak_nits);
        LOGI("hdr2sdr: %s %dx%d peak %.0f nits", outPath.c_str(),
            srcW, srcH, config.source_peak_nits);
    }

} // namespace Application
