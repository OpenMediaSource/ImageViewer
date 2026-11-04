#ifndef IMAGEVIEW_APP_SUPERRES_JOB_H
#define IMAGEVIEW_APP_SUPERRES_JOB_H

// Single-image Anime4K super-resolution worker.
//
// Unlike image_job.* this worker touches OpenGL on purpose: the four-K
// upscale goes through the public ImageGL::GlScale API (Anime4K pipeline),
// never through Image::ImScale. The ImGui panel lives in superres.cpp and only
// reads job state / calls Start() / Cancel() / Join().

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "image_job.h"   // ReadSourceImage / ConvertImageMat / WriteImageFile

namespace Application
{
    constexpr int kSuperResTargetWidth = 3840;
    constexpr int kSuperResTargetHeight = 2160;
    constexpr const char* kSuperResSuffix = "_4k";

    enum SuperResStatus
    {
        SUPERRES_STATUS_IDLE = 0,
        SUPERRES_STATUS_RUNNING = 1,
        SUPERRES_STATUS_SUCCESS = 2,
        SUPERRES_STATUS_FAILED = 3,
        SUPERRES_STATUS_CANCELLED = 4
    };

    struct SuperResSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // 0 = encode with the source's own format.
        int outputFormat = 0;
        // Anime4K preset name ("hq-a" ... "hq-d", "fast-a" ... "fast-d").
        std::string preset = "hq-a";
        // GPU intermediate texture budget in MB (0 = unlimited).
        int maxTextureMb = 0;
    };

    struct SuperResResult
    {
        SuperResStatus status = SUPERRES_STATUS_IDLE;
        std::string outputPath;
        std::string errorMessage;
        // i18n key describing the current worker phase while running.
        std::string phaseKey;
        int srcWidth = 0;
        int srcHeight = 0;
        int dstWidth = 0;
        int dstHeight = 0;
        bool usedAnime4K = false;
    };

    // Pure helpers (unit-testable).
    void ComputeSuperResTargetSize(int srcWidth, int srcHeight,
        int& dstWidth, int& dstHeight);
    std::string BuildSuperResOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    struct SuperResJob
    {
        SuperResJob() = default;
        ~SuperResJob()
        {
            Cancel();
            Join();
        }
        SuperResJob(const SuperResJob&) = delete;
        SuperResJob& operator=(const SuperResJob&) = delete;

        SuperResSettings settings;

        void Start();
        void Cancel();
        void Join();
        bool IsRunning() const;
        // Thread-safe copy of the worker's result / progress state.
        SuperResResult SnapshotResult();

    private:
        std::mutex resultMutex_;
        SuperResResult result_;
        std::atomic<bool> running_{ false };
        std::thread thread_;

        void SetPhase(const std::string& key);
        void Finish(SuperResStatus status, std::string outputPath,
            std::string errorMessage, bool usedAnime4K,
            int srcW, int srcH, int dstW, int dstH);
        static void Run(SuperResJob* job, SuperResSettings settings);
    };

} // namespace Application

#endif // IMAGEVIEW_APP_SUPERRES_JOB_H
