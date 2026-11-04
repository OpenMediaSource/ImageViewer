// Single-image SDR to HDR10 (PQ10) worker.
//
// Reads the source image, converts it to RGBA, runs the public
// ImageGL::GlHdr pipeline, and writes a 10-bit HDR10 AVIF. There is no CPU
// fallback: a missing OpenGL 3.3 environment or AV1 encoder surfaces as a
// normal failure.

#include "hdr_job.h"

#include "i18n.h"
#include "job_utils.h"

#include "glhdr.h"
#include "imagedefines.h"
#include "imageheif.h"
#include "imageformat.h"
#include "log.h"

#include <vector>

namespace Application
{
    std::string BuildHdrOutputPath(const std::string& inputPath,
        const std::string& outputDir)
    {
        return BuildOutputPath(inputPath, outputDir, kHdrSuffix, "avif");
    }

    // ========================================================================
    // HdrJob
    // ========================================================================
    HdrResult HdrJob::SnapshotResult()
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        HdrResult copy = result_;
        if (running_.load())
            copy.status = HDR_STATUS_RUNNING;
        return copy;
    }

    void HdrJob::SetPhase(const std::string& key)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.phaseKey = key;
    }

    void HdrJob::Finish(HdrStatus status, std::string outputPath,
        std::string errorMessage, int srcW, int srcH, int dstW, int dstH,
        float peakNits)
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_.status = status;
        result_.outputPath = std::move(outputPath);
        result_.errorMessage = std::move(errorMessage);
        result_.phaseKey.clear();
        result_.srcWidth = srcW;
        result_.srcHeight = srcH;
        result_.dstWidth = dstW;
        result_.dstHeight = dstH;
        result_.peakNits = peakNits;
    }

    void HdrJob::Start()
    {
        if (running_.load() || settings.inputPath.empty())
            return;
        Join();
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            HdrResult fresh;
            fresh.status = HDR_STATUS_RUNNING;
            fresh.phaseKey = "Loading image...";
            fresh.outputPath = settings.inputPath;
            result_ = fresh;
        }
        running_ = true;
        thread_ = std::thread(&HdrJob::Run, this, settings);
    }

    void HdrJob::Cancel()
    {
        running_ = false;
    }

    void HdrJob::Join()
    {
        if (thread_.joinable())
            thread_.join();
    }

    bool HdrJob::IsRunning() const
    {
        return running_.load();
    }

    void HdrJob::Run(HdrJob* job, HdrSettings settings)
    {
        const std::string inPath = settings.inputPath;
        if (!job->running_.load())
        {
            job->Finish(HDR_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), 0, 0, 0, 0, settings.peakNits);
            job->running_ = false;
            return;
        }

        int errorCode = IMAGE_ERROR_OK;
        std::string errorMessage;
        job->SetPhase("Loading image...");

        int srcW = 0, srcH = 0, channels = 0, srcFormat = 0;
        unsigned long fileSize = 0;
        if (Image::ImProbe(inPath, srcW, srcH, channels, srcFormat,
            fileSize) != 0)
            srcFormat = Format::IMAGE_FORMAT_NONE;

        if (!Format::IsNormalFormat(srcFormat) || srcW <= 0 || srcH <= 0)
        {
            LOGE("hdr: unsupported source format %d for %s",
                srcFormat, inPath.c_str());
            job->Finish(HDR_STATUS_FAILED, std::string(),
                _T("Unsupported source format"), 0, 0, 0, 0,
                settings.peakNits);
            job->running_ = false;
            return;
        }

        Image::Mat src = Image::ImRead(inPath);
        if (src.Empty())
        {
            job->Finish(HDR_STATUS_FAILED, std::string(),
                _T("Failed to read source image"), srcW, srcH, 0, 0,
                settings.peakNits);
            job->running_ = false;
            return;
        }
        srcW = src.Cols();
        srcH = src.Rows();

        if (!job->running_.load())
        {
            job->Finish(HDR_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, settings.peakNits);
            job->running_ = false;
            return;
        }

        job->SetPhase("Converting to RGBA...");
        Image::Mat rgba = ConvertImageMat(src, Format::IMAGE_FORMAT_RGBA,
            errorCode, errorMessage);
        if (rgba.Empty())
        {
            job->Finish(HDR_STATUS_FAILED, std::string(),
                errorMessage.empty()
                    ? _T("Failed to convert source image") : errorMessage,
                srcW, srcH, 0, 0, settings.peakNits);
            job->running_ = false;
            return;
        }

        if (!job->running_.load())
        {
            job->Finish(HDR_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, settings.peakNits);
            job->running_ = false;
            return;
        }

        job->SetPhase("Converting to HDR...");
        ImageGL::GlHdrConfig config = {};
        config.struct_size = static_cast<int>(sizeof(config));
        config.enabled = 1;
        config.sdr_white_nits = settings.sdrWhiteNits;
        config.diffuse_white_nits = settings.diffuseWhiteNits;
        config.peak_nits = settings.peakNits;
        config.highlight_knee = settings.highlightKnee;
        config.highlight_gamma = settings.highlightGamma;
        if (ImageGL::GlHdrConfigure(&config) != 0)
        {
            const char* lastError = ImageGL::GlHdrLastError();
            job->Finish(HDR_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("HDR conversion is not available"),
                srcW, srcH, 0, 0, settings.peakNits);
            job->running_ = false;
            return;
        }
        if (!ImageGL::GlHdrIsAvailable())
        {
            const char* lastError = ImageGL::GlHdrLastError();
            job->Finish(HDR_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("HDR conversion is not available"),
                srcW, srcH, 0, 0, settings.peakNits);
            job->running_ = false;
            return;
        }

        const size_t outSize =
            ImageGL::GlHdrConvertOutputSize(srcW, srcH);
        if (outSize == 0)
        {
            job->Finish(HDR_STATUS_FAILED, std::string(),
                _T("Failed to allocate target image"), srcW, srcH, 0, 0,
                settings.peakNits);
            job->running_ = false;
            return;
        }
        std::vector<unsigned char> rgb10(outSize);
        if (ImageGL::GlHdrConvert(rgba.Data(), Format::IMAGE_FORMAT_RGBA,
            srcW, srcH, rgb10.data()) != 0)
        {
            const char* lastError = ImageGL::GlHdrLastError();
            job->Finish(HDR_STATUS_FAILED, std::string(),
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("HDR conversion failed"),
                srcW, srcH, 0, 0, settings.peakNits);
            LOGE("hdr: GlHdrConvert failed for %s (%s)",
                inPath.c_str(), ImageGL::GlHdrLastError());
            job->running_ = false;
            return;
        }

        if (!job->running_.load())
        {
            job->Finish(HDR_STATUS_CANCELLED, std::string(),
                _T("Cancelled"), srcW, srcH, 0, 0, settings.peakNits);
            job->running_ = false;
            return;
        }

        job->SetPhase("Writing output...");
        const std::string outPath =
            BuildHdrOutputPath(inPath, settings.outputDir);

        HeifHdrWriteOptions options = {};
        options.struct_size = static_cast<int>(sizeof(options));
        options.quality = settings.quality;
        options.speed = settings.speed;
        options.threads = 0;
        options.full_chroma = 1;
        options.peak_nits = settings.peakNits;
        options.min_nits = 0.005;

        const int writeResult = HeifWriteHdrAvif(outPath.c_str(),
            srcW, srcH, rgb10.data(), &options);
        if (writeResult != IMAGE_ERROR_OK)
        {
            const char* lastError = HeifHdrLastError();
            job->Finish(HDR_STATUS_FAILED, outPath,
                lastError != nullptr && *lastError != '\0'
                    ? lastError : _T("Failed to write output image"),
                srcW, srcH, srcW, srcH, settings.peakNits);
            LOGE("hdr: write failed %s (%d %s)", outPath.c_str(),
                writeResult, HeifHdrLastError());
            job->running_ = false;
            return;
        }

        job->Finish(HDR_STATUS_SUCCESS, outPath, std::string(),
            srcW, srcH, srcW, srcH, settings.peakNits);
        LOGI("hdr: %s %dx%d peak %.0f nits", outPath.c_str(),
            srcW, srcH, settings.peakNits);
        job->running_ = false;
    }

} // namespace Application
