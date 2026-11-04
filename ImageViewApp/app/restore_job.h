#ifndef IMAGEVIEW_APP_RESTORE_JOB_H
#define IMAGEVIEW_APP_RESTORE_JOB_H

// Single-image Anime4K restore worker.
//
// Runs the public ImageGL::GlRestore API (Anime4K restore filters) at the
// source resolution — no rescaling — and writes the result file. The ImGui
// panel lives in restore.cpp and only reads job state / calls Start() /
// Cancel() / Join().

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "image_job.h"   // ReadSourceImage / ConvertImageMat / WriteImageFile
#include "glrestore.h"   // ImageGL::GlRestoreMode

namespace Application
{
    constexpr const char* kRestoreSuffix = "_restore";

    enum RestoreStatus
    {
        RESTORE_STATUS_IDLE = 0,
        RESTORE_STATUS_RUNNING = 1,
        RESTORE_STATUS_SUCCESS = 2,
        RESTORE_STATUS_FAILED = 3,
        RESTORE_STATUS_CANCELLED = 4
    };

    struct RestoreSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // 0 = encode with the source's own format.
        int outputFormat = 0;
        // ImageGL::GlRestoreMode (GlRestoreMode enum value as int).
        int restoreMode = ImageGL::GL_RESTORE_CNN_VL;
        // GPU intermediate texture budget in MB (0 = unlimited).
        int maxTextureMb = 0;
    };

    struct RestoreResult
    {
        RestoreStatus status = RESTORE_STATUS_IDLE;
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

    // Pure helper (unit-testable).
    std::string BuildRestoreOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    struct RestoreJob
    {
        RestoreJob() = default;
        ~RestoreJob()
        {
            Cancel();
            Join();
        }
        RestoreJob(const RestoreJob&) = delete;
        RestoreJob& operator=(const RestoreJob&) = delete;

        RestoreSettings settings;

        void Start();
        void Cancel();
        void Join();
        bool IsRunning() const;
        // Thread-safe copy of the worker's result / progress state.
        RestoreResult SnapshotResult();

    private:
        std::mutex resultMutex_;
        RestoreResult result_;
        std::atomic<bool> running_{ false };
        std::thread thread_;

        void SetPhase(const std::string& key);
        void Finish(RestoreStatus status, std::string outputPath,
            std::string errorMessage, int srcW, int srcH, int dstW, int dstH);
        static void Run(RestoreJob* job, RestoreSettings settings);
    };

} // namespace Application

#endif // IMAGEVIEW_APP_RESTORE_JOB_H
