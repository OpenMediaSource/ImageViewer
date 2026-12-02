#ifndef IMAGEVIEW_APP_SPLIT_JOB_H
#define IMAGEVIEW_APP_SPLIT_JOB_H

// Native multi-frame split job.
//
// A native-format file (raw pixel dump) may store several frames back to back.
// Each frame occupies exactly CalculateImageSize(width, height, format) bytes,
// so splitting is a straight byte-range copy: no decode and no conversion.
//
// This header stays free of ImGui / OpenGL dependencies. The floating window
// in split.* only reads job state and calls BuildPlan() / Start() / Cancel() /
// Join().

#include <atomic>
#include <string>
#include <vector>

#include "image_job.h"   // BatchProgress

namespace Application
{
    enum SplitFrameStatus
    {
        SPLIT_STATUS_NONE = 0xFF,
        SPLIT_STATUS_FAILED = -1,
        SPLIT_STATUS_SUCCESS = 0,
        SPLIT_STATUS_SKIPPED = 1
    };

    struct SplitSettings
    {
        std::string outputDir;
        std::string nameTemplate = "{name}_{index}";
        int startIndex = 1;
        int numberWidth = 4;
        bool skipExisting = true;
    };

    struct SplitFrameItem
    {
        int index = 0;
        std::string outFile;
        int status = SPLIT_STATUS_NONE;
        std::string message;
    };

    struct SplitJob
    {
        SplitSettings settings;

        // Input snapshot filled by BuildPlan() from the owning ImageContext.
        std::string inputPath;
        int format = 0;
        int width = 0;
        int height = 0;
        unsigned long fileSize = 0;
        int frameCount = 0;
        unsigned int frameBytes = 0;
        std::string extension;

        std::vector<SplitFrameItem> items;
        BatchProgress progress;
        std::atomic<int> skippedCount{ 0 };

        std::string planSignature;
        std::string planMessage;
        bool planValid = false;

        // UI-only: the default output directory is seeded once from the source
        // file, so clearing the field is not silently undone every frame.
        bool outputDirInitialized = false;

        // Rebuild the frame list and output names from the current native
        // settings. Single-frame files are rejected: this operation only
        // supports files with more than one frame.
        void BuildPlan(const std::string& inputPath, int format,
            int width, int height, unsigned long fileSize);

        // Signature used by the UI to rebuild the plan only when the source
        // settings or naming options changed.
        static std::string BuildSignature(const std::string& inputPath,
            int format, int width, int height, unsigned long fileSize,
            const SplitSettings& settings);

        bool CanStart() const;
        void Start();
        void Cancel();
        void Join();
        bool IsRunning() const;

    private:
        static void Run(SplitJob* job);
    };

} // namespace Application

#endif // IMAGEVIEW_APP_SPLIT_JOB_H
