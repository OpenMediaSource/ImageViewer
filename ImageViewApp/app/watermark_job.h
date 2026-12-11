#ifndef IMAGEVIEW_APP_WATERMARK_JOB_H
#define IMAGEVIEW_APP_WATERMARK_JOB_H

#include <string>
#include <vector>

#include "image_job.h"

namespace Application
{
    constexpr const char* kWatermarkedSuffix = "_watermarked";

    struct BatchWatermarkSettings
    {
        std::string text = "WATERMARK";
        int fontPixelHeight = 64;
        float color[3] = { 1.0f, 1.0f, 1.0f };
        float opacity = 0.35f;
        float centerX = 0.5f;
        float centerY = 0.5f;
        float height = 0.15f;
        float rotationDegrees = -30.0f;
        int tile = 0;
        float tileSpacing = 0.25f;
        int outputFormat = 0;
        int maxTextureMb = 0;
        int debugLog = 0;
    };

    struct BatchWatermarkJob
    {
        BatchWatermarkSettings settings;
        std::vector<int> supportedFormats;
        std::string inputDir = ".";
        std::string outputDir = ".";
        std::vector<BatchFileItem> items;
        BatchProgress progress;

        std::string scanSignature;
        std::string scanMessage;
        std::string jobError;
        bool usePlugin = false;

        std::string BuildScanSignature() const;
        bool CanStart() const;
        void ScanFiles();
        void Start();
        void Cancel();
        void Join();
        bool IsRunning() const;

    private:
        static void Run(BatchWatermarkJob* job,
            BatchWatermarkSettings settings);
    };

    bool ValidateWatermarkSettings(const BatchWatermarkSettings& settings,
        std::string& errorMessage);

    std::string BuildWatermarkOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat);

} // namespace Application

#endif // IMAGEVIEW_APP_WATERMARK_JOB_H
