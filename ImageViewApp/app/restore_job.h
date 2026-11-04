#ifndef IMAGEVIEW_APP_RESTORE_JOB_H
#define IMAGEVIEW_APP_RESTORE_JOB_H

// Single-image Anime4K restore worker.
//
// Runs the public ImageGL::GlRestore API (Anime4K restore filters) at the
// source resolution — no rescaling — and writes the result file. The ImGui
// panel lives in restore.cpp and only reads job state / calls Start() /
// Cancel() / Join().

#include <string>

#include "glrestore.h"   // ImageGL::GlRestoreMode
#include "image_job.h"   // ReadSourceImage / ConvertImageMat / WriteImageFile
#include "job_base.h"

namespace Application
{
    constexpr const char* kRestoreSuffix = "_restore";

    using RestoreStatus = JobStatus;
    using RestoreResult = JobResult;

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

    // Pure helper (unit-testable).
    std::string BuildRestoreOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    struct RestoreJob : ImageJobBase
    {
        RestoreJob() = default;
        ~RestoreJob()
        {
            Cancel();
            Join();
        }

        RestoreSettings settings;

        void Start();

    private:
        RestoreSettings runSettings_;

        void Run() override;
    };

} // namespace Application

#endif // IMAGEVIEW_APP_RESTORE_JOB_H
