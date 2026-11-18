#ifndef IMAGE_JOB_H
#define IMAGE_JOB_H

// Image jobs: the shared read/convert/write core plus the batch
// format-conversion and batch-scaling workers.
//
// The batch workers run on the CPU. In the Basic edition the GPU switch is
// never enabled, so the shared conversion core also stays on the CPU. In the
// Pro edition the core may use the GPU for large format conversions, while
// batch scaling always uses the CPU pipeline.
//
// This header must stay free of ImGui / OpenGL dependencies. The ImGui panels
// live in batch_convert.* and batch_scale.*; they only read job state and call
// ScanFiles() / Start() / Cancel() / Join().

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "image.h"
#include "imageformat.h"

namespace Application
{
    // Upper bound shared by the scale UI validation and the worker.
    constexpr int kMaxScaleDimension = 16384;
    constexpr const char* kScaledSuffix = "_scaled";

    // ------------------------------------------------------------------------
    // Shared synchronous read/convert/write core. Safe to call from workers.
    // ------------------------------------------------------------------------
    Image::Mat ReadSourceImage(const std::string& path,
        int inFormat, int width, int height, unsigned long expectedFileSize,
        int& errorCode, std::string& errorMessage,
        bool allowProbeFallback = true);

    Image::Mat ConvertImageMat(Image::Mat& src, int dstFormat,
        int& errorCode, std::string& errorMessage);

    bool WriteImageFile(const std::string& path, Image::Mat& mat,
        int dstFormat, int& errorCode, std::string& errorMessage);

    // ------------------------------------------------------------------------
    // Batch item / progress state shared by both batch modes.
    // ------------------------------------------------------------------------
    enum BatchItemStatus
    {
        BATCH_STATUS_NONE = 0xFF,
        BATCH_STATUS_FAILED = -1,
        BATCH_STATUS_SUCCESS = 0
    };

    struct BatchFileItem
    {
        int proStatus = BATCH_STATUS_NONE;
        std::string inFile;
        std::string outFile;
        std::string errorMessage;
    };

    // Owns the worker thread and the atomics it publishes. Cancelling and
    // joining is guaranteed on destruction, before the owning job (and its
    // item list) is destroyed.
    struct BatchProgress
    {
        std::atomic<bool> running{ false };
        std::atomic<int> progress{ 0 };  // 0-100
        std::atomic<int> current{ 0 };
        std::atomic<int> total{ 0 };
        std::atomic<int> successCount{ 0 };
        std::atomic<int> failCount{ 0 };
        std::mutex resultMutex;
        std::thread thread;

        BatchProgress() = default;
        ~BatchProgress();
        BatchProgress(const BatchProgress&) = delete;
        BatchProgress& operator=(const BatchProgress&) = delete;

        void Reset(int totalCount);
        void Cancel();
        void Join();
    };

    // ------------------------------------------------------------------------
    // Batch format conversion.
    // ------------------------------------------------------------------------
    struct BatchConvertSettings
    {
        int inputFormat = Format::IMAGE_FORMAT_RGB24;
        int outputFormat = Format::IMAGE_FORMAT_RGB24;
        int inputWidth = 320;
        int inputHeight = 240;
    };

    struct BatchConvertJob
    {
        BatchConvertSettings settings;
        std::string inputDir = ".";
        std::string outputDir = ".";
        std::vector<BatchFileItem> items;
        BatchProgress progress;

        void ScanFiles();
        void Start();
        void Cancel();
        void Join();
        bool IsRunning() const;

    private:
        static void Run(BatchConvertJob* job, BatchConvertSettings settings);
    };

    // ------------------------------------------------------------------------
    // Batch scaling.
    // ------------------------------------------------------------------------
    enum ScaleInterpolation
    {
        SCALE_INTERPOLATION_NEAREST = 0,
        SCALE_INTERPOLATION_BILINEAR = 1,
        SCALE_INTERPOLATION_BICUBIC = 2
    };

    struct BatchScaleSettings
    {
        int inputFormat = Format::IMAGE_FORMAT_JPEG;
        int inputWidth = 320;
        int inputHeight = 240;
        // Fixed rational scale factor (2x/4x upscale, 1/2x/1/4x downscale).
        int factorNum = 2;
        int factorDen = 1;
        int interpolation = SCALE_INTERPOLATION_BICUBIC;
    };

    struct BatchScaleJob
    {
        BatchScaleSettings settings;
        std::string inputDir = ".";
        std::string outputDir = ".";
        std::vector<BatchFileItem> items;
        BatchProgress progress;

        // Snapshot of the settings used by the last Scan Files. Start is only
        // allowed while this still matches the live settings.
        std::string scanSignature;
        std::string scanMessage;

        std::string BuildScanSignature() const;
        bool CanStart() const;
        void ScanFiles();
        void Start();
        void Cancel();
        void Join();
        bool IsRunning() const;

    private:
        static void Run(BatchScaleJob* job, BatchScaleSettings settings);
    };

    // ------------------------------------------------------------------------
    // Pure helpers (exposed for UI validation and unit tests).
    // ------------------------------------------------------------------------
    bool IsRawInputFormat(int format);
    bool IsScaleFactorValid(const BatchScaleSettings& settings);

    bool ComputeTargetSize(int srcWidth, int srcHeight,
        int factorNum, int factorDen,
        int& dstWidth, int& dstHeight, std::string& errorMessage);

    void AdjustTargetSizeForFormat(int format, int& width, int& height);

    std::string BuildScaleOutputPath(const std::string& inputPath,
        const std::string& outputDir, int format);

} // namespace Application

#endif // IMAGE_JOB_H
