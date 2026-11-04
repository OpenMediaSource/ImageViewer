#ifndef IMAGEVIEW_APP_HDR_JOB_H
#define IMAGEVIEW_APP_HDR_JOB_H

// Single-image SDR to HDR10 (PQ10) worker.
//
// Runs the public ImageGL::GlHdr API to convert an SDR source to packed
// RGB10, then writes a 10-bit HDR10 AVIF with HeifWriteHdrAvif(). The ImGui
// panel lives in hdr.cpp and only reads job state / calls Start() / Cancel()
// / Join().

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "image_job.h"   // ReadSourceImage / ConvertImageMat

namespace Application
{
    constexpr const char* kHdrSuffix = "_hdr";

    enum HdrStatus
    {
        HDR_STATUS_IDLE = 0,
        HDR_STATUS_RUNNING = 1,
        HDR_STATUS_SUCCESS = 2,
        HDR_STATUS_FAILED = 3,
        HDR_STATUS_CANCELLED = 4
    };

    struct HdrSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // ImageGL::GlHdrConfig tone-mapping parameters.
        float sdrWhiteNits = 100.0f;
        float diffuseWhiteNits = 203.0f;
        float peakNits = 1000.0f;
        float highlightKnee = 0.9f;
        float highlightGamma = 2.0f;
        // HDR10 AVIF encoder options.
        int quality = 90;
        int speed = 6;
    };

    struct HdrResult
    {
        HdrStatus status = HDR_STATUS_IDLE;
        std::string outputPath;
        std::string errorMessage;
        // i18n key describing the current worker phase while running.
        std::string phaseKey;
        int srcWidth = 0;
        int srcHeight = 0;
        int dstWidth = 0;
        int dstHeight = 0;
        float peakNits = 0.0f;
    };

    // Pure helper (unit-testable). HDR output is always RGB10 inside an
    // AVIF container, so the extension ignores the source format.
    std::string BuildHdrOutputPath(const std::string& inputPath,
        const std::string& outputDir);

    struct HdrJob
    {
        HdrJob() = default;
        ~HdrJob()
        {
            Cancel();
            Join();
        }
        HdrJob(const HdrJob&) = delete;
        HdrJob& operator=(const HdrJob&) = delete;

        HdrSettings settings;

        void Start();
        void Cancel();
        void Join();
        bool IsRunning() const;
        // Thread-safe copy of the worker's result / progress state.
        HdrResult SnapshotResult();

    private:
        std::mutex resultMutex_;
        HdrResult result_;
        std::atomic<bool> running_{ false };
        std::thread thread_;

        void SetPhase(const std::string& key);
        void Finish(HdrStatus status, std::string outputPath,
            std::string errorMessage, int srcW, int srcH, int dstW, int dstH,
            float peakNits);
        static void Run(HdrJob* job, HdrSettings settings);
    };

} // namespace Application

#endif // IMAGEVIEW_APP_HDR_JOB_H
