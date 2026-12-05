#ifndef IMAGEVIEW_APP_SCALE_JOB_H
#define IMAGEVIEW_APP_SCALE_JOB_H

// Single-image scale worker for the viewer's image window.
//
// The source Mat is snapshotted on the UI thread; the worker converts it to
// RGBA and resizes it by a rational factor (2x/4x upscale, 1/2x/1/4x
// downscale). 2x/4x upscales prefer the plugin's Anime4K scale op and fall back
// to Image::ImScale (CPU bicubic); downscales always use the CPU path, because
// the plugin only magnifies. The result is converted to the requested output
// format and written next to the source (or into the chosen output directory).
// The ImGui panel lives in app.cpp and only reads job state / calls Start() /
// Cancel() / Join().

#include <string>

#include "image.h"
#include "job_base.h"

namespace Application
{
    // Scale factors supported by the panel: upscale and downscale as exact
    // rational numbers. "label" is shown in the factor combo; "suffix" is
    // appended to the output file stem.
    struct ScaleFactor
    {
        int num;
        int den;
        const char* label;
        const char* suffix;
    };

    constexpr const ScaleFactor kScaleFactors[] = {
        { 2, 1, "2x",   "_x2" },
        { 4, 1, "4x",   "_x4" },
        { 1, 2, "1/2x", "_half" },
        { 1, 4, "1/4x", "_quarter" },
    };
    constexpr const int kScaleFactorCount =
        static_cast<int>(sizeof(kScaleFactors) / sizeof(kScaleFactors[0]));

    // Anime4K presets, same names the plugin's scale op expects. Shared by the
    // single-image and batch panels so both offer one list.
    constexpr const char* kScalePresetNames[] = {
        "hq-a", "hq-b", "hq-c", "hq-d",
        "fast-a", "fast-b", "fast-c", "fast-d"
    };
    constexpr const int kScalePresetCount =
        static_cast<int>(sizeof(kScalePresetNames) / sizeof(kScalePresetNames[0]));

    inline int ScalePresetIndex(const std::string& preset)
    {
        for (int i = 0; i < kScalePresetCount; ++i)
        {
            if (preset == kScalePresetNames[i])
                return i;
        }
        return 0;
    }

    using ScaleStatus = JobStatus;
    using ScaleResult = JobResult;

    struct ScaleSettings
    {
        std::string inputPath;
        // Empty output directory writes next to the source image.
        std::string outputDir;
        // 0 = encode with the source's own format.
        int outputFormat = 0;
        // Precomputed output path shown by the UI. When set, the worker writes
        // exactly this path so the preview and the written file cannot drift.
        std::string outputPath;
        // Rational scale factor (e.g. 2/1 upscales, 1/2 downscales).
        int factorNum = 2;
        int factorDen = 1;
        // Anime4K preset for 2x/4x upscales ("hq-a" .. "fast-d").
        std::string preset = "hq-a";
        // Plugin texture budget (0 = plugin default).
        int maxTextureMb = 0;
        // Run 2x/4x through the plugin; false forces the CPU bicubic path.
        bool useGpu = true;
    };

    // Pure helpers (unit-testable).
    // Computes the scaled target size by rounding src * num/den per side and
    // clamping to at least 1 pixel. Returns false when a dimension would
    // exceed kMaxScaleDimension.
    bool ComputeScaleTargetSize(int srcWidth, int srcHeight,
        int factorNum, int factorDen, int& dstWidth, int& dstHeight);

    struct ScaleJob : ImageJobBase
    {
        ScaleJob() = default;
        ~ScaleJob()
        {
            Cancel();
            Join();
        }

        void Start(const ScaleSettings& settings, Image::Mat src,
            int srcFormat);

    private:
        ScaleSettings runSettings_;
        Image::Mat runSrc_;
        int runSrcFormat_ = 0;

        void Run() override;
        void ResetRunState() override
        {
            runSrc_ = Image::Mat();
        }
    };

} // namespace Application

#endif // IMAGEVIEW_APP_SCALE_JOB_H
