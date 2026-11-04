#ifndef IMAGEVIEW_APP_SUPERRES_JOB_H
#define IMAGEVIEW_APP_SUPERRES_JOB_H

// Single-image Anime4K super-resolution worker.
//
// Unlike image_job.* this worker touches OpenGL on purpose: the four-K
// upscale goes through the public ImageGL::GlScale API (Anime4K pipeline),
// never through Image::ImScale. The ImGui panel lives in superres.cpp and only
// reads job state / calls Start() / Cancel() / Join().

#include <string>

#include "image_job.h"   // ReadSourceImage / ConvertImageMat / WriteImageFile
#include "job_base.h"

namespace Application
{
    constexpr int kSuperResTargetWidth = 3840;
    constexpr int kSuperResTargetHeight = 2160;
    constexpr const char* kSuperResSuffix = "_4k";

    using SuperResStatus = JobStatus;
    using SuperResResult = JobResult;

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

    // Pure helpers (unit-testable).
    void ComputeSuperResTargetSize(int srcWidth, int srcHeight,
        int& dstWidth, int& dstHeight);
    std::string BuildSuperResOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    struct SuperResJob : ImageJobBase
    {
        SuperResJob() = default;
        ~SuperResJob()
        {
            Cancel();
            Join();
        }

        SuperResSettings settings;

        void Start();

    private:
        SuperResSettings runSettings_;

        void Run() override;
    };

} // namespace Application

#endif // IMAGEVIEW_APP_SUPERRES_JOB_H
