// Single-image SDR to HDR10 (PQ10) worker.
//
// Reads the source image, converts it to RGBA, runs the GPU SDR->HDR pass in
// the imagegl plugin sandbox, and writes a 10-bit HDR10 AVIF. There is no CPU
// fallback: a missing plugin, an invalid license or a missing AV1 encoder
// surfaces as a normal failure.

#include "sdr2hdr_job.h"

#include "image_job.h"
#include "i18n.h"
#include "job_utils.h"

#include "imageplugin_client.h"

#include "imagedefines.h"
#include "imageheif.h"
#include "imageformat.h"
#include "log.h"

#include <utility>
#include <vector>

namespace Application
{
    std::string BuildSdr2HdrOutputPath(const std::string& inputPath,
        const std::string& outputDir)
    {
        return BuildOutputPath(inputPath, outputDir, kSdr2HdrSuffix, "avif");
    }

    void Sdr2HdrJob::Start()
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

    void Sdr2HdrJob::Run()
    {
        const Sdr2HdrSettings& settings = runSettings_;
        const std::string inPath = settings.inputPath;

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), 0, 0, 0, 0, 0, 0, false, settings.peakNits);
            return;
        }

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        SetPhase("Loading image...");

        int srcW = 0, srcH = 0, channels = 0, srcFormat = 0;
        unsigned long fileSize = 0;
        if (Image::ImProbe(inPath, srcW, srcH, channels, srcFormat,
            fileSize) != 0)
            srcFormat = Format::IMAGE_FORMAT_NONE;

        if (!Format::IsNormalFormat(srcFormat) || srcW <= 0 || srcH <= 0)
        {
            LOGE("sdr2hdr: unsupported source format %d for %s",
                srcFormat, inPath.c_str());
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Unsupported source format"), 0, 0, 0, 0, 0, 0, false,
                settings.peakNits);
            return;
        }

        Image::Mat src = Image::ImRead(inPath);
        if (src.Empty())
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Failed to read source image"), srcW, srcH, 0, 0,
                0, 0, false, settings.peakNits);
            return;
        }
        srcW = src.Cols();
        srcH = src.Rows();

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, 0, 0, false,
                settings.peakNits);
            return;
        }

        SetPhase("Converting to RGBA...");
        // Arena-backed when possible: the plugin then reads the RGBA pixels
        // where ConvertImageMatInto already wrote them.
        Image::Mat rgba = AllocatePluginTargetForOp(IVP_OP_SDR2HDR, srcW, srcH);
        if (rgba.Empty() ||
            !ConvertImageMatInto(src, rgba, Format::IMAGE_FORMAT_RGBA,
                errorCode, errorMessage))
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                errorMessage.empty()
                    ? _T("Failed to convert source image") : errorMessage,
                srcW, srcH, 0, 0, 0, 0, false, settings.peakNits);
            return;
        }

        if (Cancelled())
        {
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, 0, 0, false,
                settings.peakNits);
            return;
        }

        SetPhase("Converting to HDR...");
        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        if (!client.Initialize() || !client.HasOp(IVP_OP_SDR2HDR))
        {
            const std::string& lastError = client.LastError();
            Finish(JOB_STATUS_FAILED, std::string(),
                lastError.empty()
                    ? _T("HDR conversion is not available") : lastError,
                srcW, srcH, 0, 0, 0, 0, false, settings.peakNits);
            return;
        }

        // Packed RGB10: 3 x uint16 per pixel. The plugin writes straight into
        // this buffer, so keep it arena-backed when the sandbox exposes one.
        const size_t outSize = static_cast<size_t>(srcW) *
            static_cast<size_t>(srcH) * 6u;
        if (outSize == 0)
        {
            Finish(JOB_STATUS_FAILED, std::string(),
                _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                0, 0, false, settings.peakNits);
            return;
        }
        std::vector<unsigned char> fallback;
        unsigned char* arena = client.AllocateArenaFor(IVP_OP_SDR2HDR,
            outSize);
        unsigned char* rgb10 = arena;
        if (rgb10 == nullptr)
        {
            fallback.resize(outSize);
            rgb10 = fallback.data();
        }

        Plugins::Sdr2HdrParams params;
        params.sdrWhiteNits = settings.sdrWhiteNits;
        params.diffuseWhiteNits = settings.diffuseWhiteNits;
        params.peakNits = settings.peakNits;
        params.highlightKnee = settings.highlightKnee;
        params.highlightGamma = settings.highlightGamma;

        std::string pluginError;
        const bool converted = client.Sdr2Hdr(rgba.Data(), srcW, srcH, rgb10,
            outSize, params, pluginError);
        if (!converted)
        {
            if (arena != nullptr)
                client.ReleaseArena(arena);
            Finish(JOB_STATUS_FAILED, std::string(),
                pluginError.empty()
                    ? _T("HDR conversion failed") : pluginError,
                srcW, srcH, 0, 0, 0, 0, false, settings.peakNits);
            LOGE("sdr2hdr: plugin convert failed for %s (%s)",
                inPath.c_str(), pluginError.c_str());
            return;
        }

        if (Cancelled())
        {
            if (arena != nullptr)
                client.ReleaseArena(arena);
            Finish(JOB_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, 0, 0, false,
                settings.peakNits);
            return;
        }

        SetPhase("Writing output...");
        const std::string outPath =
            BuildSdr2HdrOutputPath(inPath, settings.outputDir);

        HeifHdrWriteOptions options = {};
        options.struct_size = static_cast<int>(sizeof(options));
        options.quality = settings.quality;
        options.speed = settings.speed;
        options.threads = 0;
        options.full_chroma = 1;
        options.peak_nits = settings.peakNits;
        options.min_nits = 0.005;

        const int writeResult = HeifWriteHdrAvif(outPath.c_str(),
            srcW, srcH, rgb10, &options);
        if (arena != nullptr)
            client.ReleaseArena(arena);
        if (writeResult != IMAGE_ERROR_OK)
        {
            const char* lastError = HeifHdrLastError();
            Finish(JOB_STATUS_FAILED, outPath,
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("Failed to write output image"),
                srcW, srcH, srcW, srcH, 0, 0, false, settings.peakNits);
            LOGE("sdr2hdr: write failed %s (%d %s)", outPath.c_str(),
                writeResult, HeifHdrLastError());
            return;
        }

        Finish(JOB_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, srcW, srcH, 0, 0, false, settings.peakNits);
        LOGI("sdr2hdr: %s %dx%d peak %.0f nits", outPath.c_str(),
            srcW, srcH, settings.peakNits);
    }

} // namespace Application
