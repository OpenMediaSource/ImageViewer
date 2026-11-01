#ifndef IMAGEVIEW_APP_DENOISE_JOB_H
#define IMAGEVIEW_APP_DENOISE_JOB_H

// Single-image denoise worker for the viewer's image window.
//
// The source Mat is snapshotted on the UI thread; the worker runs the public
// Image::ImDenoise API (GPU first for large RGBA images, CPU otherwise),
// converts the result to the requested output format and writes it next to the
// source (or into the chosen output directory). The ImGui panel lives in
// app.cpp and only reads job state / calls Start() / Cancel() / Join().

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "image.h"

namespace Application
{
    constexpr const char* kDenoiseSuffix = "_denoise";

    enum DenoiseStatus
    {
        DENOISE_STATUS_IDLE = 0,
        DENOISE_STATUS_RUNNING = 1,
        DENOISE_STATUS_SUCCESS = 2,
        DENOISE_STATUS_FAILED = 3,
        DENOISE_STATUS_CANCELLED = 4
    };

    // Algorithm values match Image::ImDenoise's legacy int codes.
    enum DenoiseAlgorithmIndex
    {
        DENOISE_ALGO_AVERAGE = 1,
        DENOISE_ALGO_MEDIAN = 2,
        DENOISE_ALGO_GAUSSIAN = 3
    };

    struct DenoiseSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // 0 = encode with the source's own format.
        int outputFormat = 0;
        // Image::ImDenoise algorithm code (DENOISE_ALGO_*).
        int algorithm = DENOISE_ALGO_AVERAGE;
    };

    struct DenoiseResult
    {
        DenoiseStatus status = DENOISE_STATUS_IDLE;
        std::string outputPath;
        std::string errorMessage;
        // i18n key describing the current worker phase while running.
        std::string phaseKey;
        int progress = 0;
        int srcWidth = 0;
        int srcHeight = 0;
        int dstWidth = 0;
        int dstHeight = 0;
        int srcFormat = 0;
        int dstFormat = 0;
    };

    // Pure helper (unit-testable).
    std::string BuildDenoiseOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    struct DenoiseJob
    {
        DenoiseJob() = default;
        ~DenoiseJob()
        {
            cancel_ = true;
            Join();
        }
        DenoiseJob(const DenoiseJob&) = delete;
        DenoiseJob& operator=(const DenoiseJob&) = delete;

        void Start(const DenoiseSettings& settings, Image::Mat src,
            int srcFormat);
        void Cancel();
        void Join();
        bool IsRunning() const;

        // Thread-safe copy of the worker's result / progress state.
        DenoiseResult SnapshotResult();

        // Join a finished worker and copy its result. Returns true once per
        // completed job; call from the UI thread every frame.
        bool Poll(DenoiseResult& out);

    private:
        std::mutex resultMutex_;
        DenoiseResult result_;
        std::atomic<bool> running_{ false };
        std::atomic<bool> cancel_{ false };
        std::atomic<bool> completed_{ false };
        std::thread thread_;

        void SetPhase(const std::string& key, int progress);
        void Finish(DenoiseStatus status, std::string outputPath,
            std::string errorMessage, int srcW, int srcH, int dstW, int dstH,
            int srcFormat, int dstFormat);
        static void Run(DenoiseJob* job, DenoiseSettings settings,
            Image::Mat src, int srcFormat);
    };

} // namespace Application

#endif // IMAGEVIEW_APP_DENOISE_JOB_H
