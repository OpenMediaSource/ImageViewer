#ifndef IMAGEVIEW_APP_DEBLUR_JOB_H
#define IMAGEVIEW_APP_DEBLUR_JOB_H

// Single-image deblur worker for the viewer's image window.
//
// Unlike denoise there is no CPU implementation to fall back to: ImageViewLib
// has no deblur API, so this job always goes through the imagegl plugin's
// Anime4K deblur (IVP_OP_DEBLUR). When the plugin or the op is missing the job
// fails with the reason instead of quietly returning an unmodified image.
//
// The source Mat is snapshotted on the UI thread; the worker converts to RGBA8,
// runs the plugin, converts back to the source layout, encodes the requested
// output format and writes it next to the source (or into the chosen directory).
// The ImGui panel lives in app.cpp and only reads job state / calls Start() /
// Cancel().

#include <string>

#include "image.h"
#include "job_base.h"
#include "imageplugin/configs.h"

namespace Application
{
    constexpr const char* kDeblurSuffix = "_deblur";

    using DeblurStatus = JobStatus;
    using DeblurResult = JobResult;

    struct DeblurSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // 0 = encode with the source's own format.
        int outputFormat = 0;
        // IVP_DEBLUR_* - OFF is not offered by the UI, it means "no work".
        int mode = IVP_DEBLUR_ORIGINAL;
        // Plugin texture budget (0 = plugin default).
        int maxTextureMb = 0;
    };

    // Pure helper (unit-testable).
    std::string BuildDeblurOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

    struct DeblurJob : ImageJobBase
    {
        DeblurJob() = default;
        ~DeblurJob()
        {
            Cancel();
            Join();
        }

        void Start(const DeblurSettings& settings, Image::Mat src,
            int srcFormat);

    private:
        DeblurSettings runSettings_;
        Image::Mat runSrc_;
        int runSrcFormat_ = 0;

        void Run() override;
        void ResetRunState() override
        {
            runSrc_ = Image::Mat();
        }
    };

} // namespace Application

#endif // IMAGEVIEW_APP_DEBLUR_JOB_H
