#ifndef IMAGEVIEW_APP_SCALE_JOB_H
#define IMAGEVIEW_APP_SCALE_JOB_H

// Single-image scale worker for the viewer's image window.
//
// The source Mat is snapshotted on the UI thread; the worker converts it to
// RGBA and upscales it by an exact 2x/4x factor with the Anime4K GlScale
// pipeline (GPU). When the GPU pipeline is unavailable the job falls back to
// a CPU bicubic resize of the same target size. The result is converted to
// the requested output format and written next to the source (or into the
// chosen output directory). The ImGui panel lives in app.cpp and only reads
// job state / calls Start() / Cancel() / Join().

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "image.h"

namespace Application
{
    // Anime4K presets accepted by ImageGL::GlScaleConfigure.
    constexpr const char* kScalePresetNames[] = {
        "hq-a", "hq-b", "hq-c", "hq-d",
        "fast-a", "fast-b", "fast-c", "fast-d"
    };
    constexpr const int kScalePresetCount =
        static_cast<int>(sizeof(kScalePresetNames) / sizeof(kScalePresetNames[0]));

    // Exact upscale factors supported by the Anime4K pipeline.
    constexpr const int kScaleFactors[] = { 2, 4 };
    constexpr const int kScaleFactorCount =
        static_cast<int>(sizeof(kScaleFactors) / sizeof(kScaleFactors[0]));

    enum ScaleStatus
    {
        SCALE_STATUS_IDLE = 0,
        SCALE_STATUS_RUNNING = 1,
        SCALE_STATUS_SUCCESS = 2,
        SCALE_STATUS_FAILED = 3,
        SCALE_STATUS_CANCELLED = 4
    };

    struct ScaleSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // 0 = encode with the source's own format.
        int outputFormat = 0;
        // Index into kScalePresetNames.
        int presetIndex = 0;
        // Exact upscale factor (2 or 4).
        int factor = 2;
    };

    struct ScaleResult
    {
        ScaleStatus status = SCALE_STATUS_IDLE;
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
        // True when the Anime4K GPU pipeline produced the result; false when
        // the CPU bicubic fallback was used.
        bool usedGpu = false;
    };

    // Pure helper (unit-testable).
    std::string BuildImageScaleOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat, int factor);

    struct ScaleJob
    {
        ScaleJob() = default;
        ~ScaleJob()
        {
            cancel_ = true;
            Join();
        }
        ScaleJob(const ScaleJob&) = delete;
        ScaleJob& operator=(const ScaleJob&) = delete;

        void Start(const ScaleSettings& settings, Image::Mat src,
            int srcFormat);
        void Cancel();
        void Join();
        bool IsRunning() const;

        // Thread-safe copy of the worker's result / progress state.
        ScaleResult SnapshotResult();

        // Join a finished worker and copy its result. Returns true once per
        // completed job; call from the UI thread every frame.
        bool Poll(ScaleResult& out);

    private:
        std::mutex resultMutex_;
        ScaleResult result_;
        std::atomic<bool> running_{ false };
        std::atomic<bool> cancel_{ false };
        std::atomic<bool> completed_{ false };
        std::thread thread_;

        void SetPhase(const std::string& key, int progress);
        void Finish(ScaleStatus status, std::string outputPath,
            std::string errorMessage, int srcW, int srcH, int dstW, int dstH,
            int srcFormat, int dstFormat, bool usedGpu);
        static void Run(ScaleJob* job, ScaleSettings settings,
            Image::Mat src, int srcFormat);
    };

} // namespace Application

#endif // IMAGEVIEW_APP_SCALE_JOB_H
