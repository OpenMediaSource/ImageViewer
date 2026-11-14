#ifndef IMAGEVIEW_APP_HDR2SDR_JOB_H
#define IMAGEVIEW_APP_HDR2SDR_JOB_H

#include <string>
#include <vector>

#include "imageformat.h"
#include "job_base.h"

namespace Application
{
    constexpr const char* kHdr2SdrSuffix = "_sdr";

    using Hdr2SdrStatus = JobStatus;
    using Hdr2SdrResult = JobResult;

    struct Hdr2SdrSettings
    {
        std::string inputPath;
        std::string outputDir;
        int outputFormat = Format::IMAGE_FORMAT_PNG;
        int tonemapOperator = 0;
        float targetNits = 100.0f;
        float sourcePeakNits = 0.0f;
        float exposure = 0.0f;
    };

    std::string BuildHdr2SdrOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    struct Hdr2SdrJob : ImageJobBase
    {
        Hdr2SdrJob() = default;
        ~Hdr2SdrJob()
        {
            Cancel();
            Join();
        }

        Hdr2SdrSettings settings;

        void Start();

    private:
        Hdr2SdrSettings runSettings_;

        void Run() override;
    };

} // namespace Application

#endif // IMAGEVIEW_APP_HDR2SDR_JOB_H
