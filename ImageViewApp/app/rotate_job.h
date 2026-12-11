#ifndef IMAGEVIEW_APP_ROTATE_JOB_H
#define IMAGEVIEW_APP_ROTATE_JOB_H

// Single-image rotate worker for the viewer's image window.
//
// The source Mat is snapshotted on the UI thread; the worker converts it to
// RGBA8, runs ImageProcess::RotateImage (CPU) and converts the result to the
// requested output format before writing it next to the source (or into the
// chosen output directory). The ImGui panel lives in app.cpp and only reads
// job state / calls Start() / Cancel() / Join().

#include <string>

#include "image.h"
#include "job_base.h"

namespace Application
{
    constexpr const char* kRotateSuffix = "_rotate";

    using RotateStatus = JobStatus;
    using RotateResult = JobResult;

    // Interpolation choices shown in the panel; the values map one-to-one to
    // ImageProcess::Interpolation. Right angles never sample neighbours, so
    // the choice only affects custom angles.
    enum RotateInterpolationIndex
    {
        ROTATE_INTERP_NEAREST = 0,
        ROTATE_INTERP_BILINEAR = 1,
        ROTATE_INTERP_BICUBIC = 2
    };

    struct RotateSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // 0 = encode with the source's own format.
        int outputFormat = 0;
        // Rotation angle in degrees, clockwise positive. 90/180/270 are
        // exact pixel remaps and swap the output dimensions; every other
        // angle rotates inside the source-size canvas and fills uncovered
        // corners with black.
        float angleDegrees = 90.0f;
        // ROTATE_INTERP_* (only sampled for non-right angles).
        int interpolation = ROTATE_INTERP_NEAREST;
    };

    // Pure helpers (unit-testable).
    // Wraps any angle into [0, 360).
    float NormalizeRotateAngle(float angleDegrees);
    // True when the normalized angle is 0/90/180/270 (exact pixel remap).
    bool IsRotateRightAngle(float angleDegrees);
    // Output size: right angles swap width/height, other angles keep the
    // source size (rotation happens inside the original canvas).
    void ComputeRotateOutputSize(int srcWidth, int srcHeight,
        float angleDegrees, int& dstWidth, int& dstHeight);
    std::string BuildRotateOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    struct RotateJob : ImageJobBase
    {
        RotateJob() = default;
        ~RotateJob()
        {
            Cancel();
            Join();
        }

        void Start(const RotateSettings& settings, Image::Mat src,
            int srcFormat);

    private:
        RotateSettings runSettings_;
        Image::Mat runSrc_;
        int runSrcFormat_ = 0;

        void Run() override;
        void ResetRunState() override
        {
            runSrc_ = Image::Mat();
        }
    };

} // namespace Application

#endif // IMAGEVIEW_APP_ROTATE_JOB_H
