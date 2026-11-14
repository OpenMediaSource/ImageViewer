#ifndef IMAGEVIEW_APP_SDR2HDR_JOB_H
#define IMAGEVIEW_APP_SDR2HDR_JOB_H

// Single-image SDR to HDR10 (PQ10) worker.
//
// Runs the public ImageGL::GlSdr2Hdr API to convert an SDR source to packed
// RGB10, then writes a 10-bit HDR10 AVIF with HeifWriteHdrAvif(). The ImGui
// panel lives in sdr2hdr.cpp and only reads job state / calls Start() / Cancel()
// / Join().

#include <string>

#include "image_job.h"   // ReadSourceImage / ConvertImageMat
#include "job_base.h"

namespace Application
{
    constexpr const char* kSdr2HdrSuffix = "_hdr";

    using Sdr2HdrStatus = JobStatus;
    using Sdr2HdrResult = JobResult;

    struct Sdr2HdrSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // ImageGL::GlSdr2HdrConfig tone-mapping parameters.
        float sdrWhiteNits = 100.0f;
        float diffuseWhiteNits = 203.0f;
        float peakNits = 1000.0f;
        float highlightKnee = 0.9f;
        float highlightGamma = 2.0f;
        // HDR10 AVIF encoder options.
        int quality = 90;
        int speed = 6;
    };

    // Pure helper (unit-testable). HDR output is always RGB10 inside an
    // AVIF container, so the extension ignores the source format.
    std::string BuildSdr2HdrOutputPath(const std::string& inputPath,
        const std::string& outputDir);

    struct Sdr2HdrJob : ImageJobBase
    {
        Sdr2HdrJob() = default;
        ~Sdr2HdrJob()
        {
            Cancel();
            Join();
        }

        Sdr2HdrSettings settings;

        void Start();

    private:
        Sdr2HdrSettings runSettings_;

        void Run() override;
    };

} // namespace Application

#endif // IMAGEVIEW_APP_SDR2HDR_JOB_H
