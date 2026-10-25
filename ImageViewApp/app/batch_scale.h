#ifndef IMAGEVIEW_APP_BATCH_SCALE_H
#define IMAGEVIEW_APP_BATCH_SCALE_H

// Batch image scaling mode: state, worker and ImGui panel.
//
// The batch context owns the file list, progress flags and the scaling worker
// thread. Rendering lives entirely in batch_scale.cpp; app.cpp only creates /
// destroys the context and calls RenderBatchScaleWindow().

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "imageformat.h"

namespace Application
{
    struct BatchScaleContext
    {
        static constexpr int kStatusNone = 0xFF;
        static constexpr int kStatusFailed = -1;
        static constexpr int kStatusSuccess = 0;

        enum ScaleInterpolation
        {
            SCALE_INTERPOLATION_NEAREST = 0,
            SCALE_INTERPOLATION_BILINEAR = 1,
            SCALE_INTERPOLATION_BICUBIC = 2
        };

        struct BatchProStatus
        {
            int proStatus = kStatusNone;
            std::string inFile;
            std::string outFile;
            std::string errorMessage;
        };

        struct JobSettings
        {
            int inputFormat = Format::IMAGE_FORMAT_JPEG;
            int inputWidth = 0;
            int inputHeight = 0;
            int targetWidth = 0;
            int targetHeight = 0;
            bool allowUpscale = false;
            int interpolation = SCALE_INTERPOLATION_BICUBIC;
        };

        // ---- Batch scaling state ----
        std::string batchInputDir = ".";
        std::string batchOutputDir = ".";

        std::vector<BatchProStatus> batchProStatus;
        std::atomic<bool> batchRunning{ false };
        std::atomic<int> batchProgress{ 0 };  // 0-100
        std::atomic<int> batchCurrent{ 0 };
        std::atomic<int> batchTotal{ 0 };
        std::atomic<int> batchSuccessCount{ 0 };
        std::atomic<int> batchFailCount{ 0 };
        std::mutex resultMutex;
        std::thread batchThread;

        // ---- Source settings ----
        int batchInputWidth = 320;
        int batchInputHeight = 240;
        int batchInputFormat = Format::IMAGE_FORMAT_JPEG;
        int rawInputFormat = Format::IMAGE_FORMAT_RGB24;
        int lastInIdx = 0;
        int curInIdx = 0;
        std::vector<int> supportedFormats;
        std::vector<int> rawFormats;

        // ---- Scale settings ----
        int targetWidth = 800;
        int targetHeight = 600;
        bool allowUpscale = false;
        int interpolation = SCALE_INTERPOLATION_BICUBIC;
        JobSettings job;

        // Snapshot of the settings used by the last Scan Files. Start is only
        // allowed while this still matches the live UI settings.
        std::string scanSignature;
        std::string scanMessage;
    };

    // Create a batch context and select a sensible default raw input format.
    BatchScaleContext* CreateBatchScaleContext(
        const std::vector<int>& supportedFormats);

    // Cancel and join a running batch, then free the context.
    void DestroyBatchScaleContext(BatchScaleContext*& batchCtx);

    // Render the full-screen batch scaling panel.
    void RenderBatchScaleWindow(BatchScaleContext* batchCtx);

} // namespace Application

#endif // IMAGEVIEW_APP_BATCH_SCALE_H
