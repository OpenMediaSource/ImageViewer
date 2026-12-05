#ifndef IMAGEVIEW_APP_DENOISE_JOB_H
#define IMAGEVIEW_APP_DENOISE_JOB_H

// Single-image denoise worker for the viewer's image window.
//
// The source Mat is snapshotted on the UI thread; the worker either runs the
// public Image::ImDenoise API (CPU filters) or the imagegl plugin's bilateral
// denoise, converts the result to the requested output format and writes it
// next to the source (or into the chosen output directory). The ImGui panel
// lives in app.cpp and only reads job state / calls Start() / Cancel() / Join().

#include <string>

#include "image.h"
#include "job_base.h"

namespace Application
{
    constexpr const char* kDenoiseSuffix = "_denoise";

    using DenoiseStatus = JobStatus;
    using DenoiseResult = JobResult;

    // Algorithm values 1..3 match Image::ImDenoise's legacy int codes and stay
    // on the CPU. Values 4..6 select the plugin's bilateral denoise; they do not
    // replace the CPU filters, they are extra choices in the same dropdown.
    enum DenoiseAlgorithmIndex
    {
        DENOISE_ALGO_AVERAGE = 1,
        DENOISE_ALGO_MEDIAN = 2,
        DENOISE_ALGO_GAUSSIAN = 3,
        DENOISE_ALGO_GPU_MEAN = 4,
        DENOISE_ALGO_GPU_MEDIAN = 5,
        DENOISE_ALGO_GPU_MODE = 6
    };

    struct DenoiseSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // 0 = encode with the source's own format.
        int outputFormat = 0;
        // Image::ImDenoise algorithm code (DENOISE_ALGO_*) or a GPU choice.
        int algorithm = DENOISE_ALGO_AVERAGE;
        // Plugin texture budget for the GPU choices (0 = plugin default).
        int maxTextureMb = 0;
    };

    // Pure helper (unit-testable).
    std::string BuildDenoiseOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    struct DenoiseJob : ImageJobBase
    {
        DenoiseJob() = default;
        ~DenoiseJob()
        {
            Cancel();
            Join();
        }

        void Start(const DenoiseSettings& settings, Image::Mat src,
            int srcFormat);

    private:
        DenoiseSettings runSettings_;
        Image::Mat runSrc_;
        int runSrcFormat_ = 0;

        void Run() override;
        void ResetRunState() override
        {
            runSrc_ = Image::Mat();
        }
    };

} // namespace Application

#endif // IMAGEVIEW_APP_DENOISE_JOB_H
