#ifndef IMAGE_JOB_H
#define IMAGE_JOB_H

// Image jobs: the shared read/convert/write core plus the batch
// format-conversion and batch-scaling workers.
//
// The batch workers run on the CPU: the shared conversion core is CPU-only and
// scaling always uses the CPU pipeline.
//
// This header must stay free of ImGui / OpenGL dependencies. The ImGui panels
// live in batch_convert.* and batch_scale.*; they only read job state and call
// ScanFiles() / Start() / Cancel() / Join().

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "image.h"
#include "imageformat.h"
#include "imageplugin/configs.h"

namespace Application
{
    // Upper bound shared by the scale UI validation and the worker.
    constexpr int kMaxScaleDimension = 16384;
    constexpr const char* kScaledSuffix = "_scaled";
    constexpr const char* kPostSuffix = "_post";

    // ------------------------------------------------------------------------
    // Shared synchronous read/convert/write core. Safe to call from workers.
    // ------------------------------------------------------------------------
    Image::Mat ReadSourceImage(const std::string& path,
        int inFormat, int width, int height, unsigned long expectedFileSize,
        int& errorCode, std::string& errorMessage,
        bool allowProbeFallback = true);

    // Read one frame from a native-format (raw pixel dump) file that stores
    // several frames back to back. `frameIndex` selects the frame; the offset
    // is frameIndex * CalculateImageSize(width, height, format).
    Image::Mat ReadNativeFrame(const std::string& path, int format,
        int width, int height, int frameIndex,
        int& errorCode, std::string& errorMessage);

    Image::Mat ConvertImageMat(Image::Mat& src, int dstFormat,
        int& errorCode, std::string& errorMessage);

    // Same conversion, but into storage the caller already allocated (must have
    // the source's dimensions, 8-bit, and the layout dstFormat implies). Used to
    // convert straight into a plugin-arena target so the pixels never have to be
    // copied a second time on their way to the sandbox.
    bool ConvertImageMatInto(Image::Mat& src, Image::Mat& dst, int dstFormat,
        int& errorCode, std::string& errorMessage);

    // Allocate an RGBA8 Mat for a plugin result. The memory comes from the
    // sandbox's shared arena when it is available - the plugin then writes the
    // result directly into it - and from the heap otherwise, so callers need no
    // separate fallback path. `opcode` selects the sandbox with that operation
    // so the target and its consumer share the same arena ownership.
    Image::Mat AllocatePluginTarget(int width, int height,
        uint32_t opcode = 0);

    // Same contract as AllocatePluginTarget(), for a raw pixel format that the
    // plugin can write directly (RGBA8 / RGB24 / Y8). Arena-backed when
    // possible, heap otherwise; an empty Mat when the format has no simple
    // packed layout.
    Image::Mat AllocatePluginTargetForFormat(int width, int height,
        int format, uint32_t opcode = 0);

    // Explicit opcode-first alias used by jobs whose output opcode is a
    // compile-time constant.
    Image::Mat AllocatePluginTargetForOp(uint32_t opcode, int width, int height);

    // Format conversion with the GPU plugin as the fast path and the CPU path
    // (ConvertImageMat) as the fallback. `usedPlugin` reports which one ran, so
    // callers can log or measure it. The plugin is only tried when the pair has
    // a conversion shader, the dimensions fit a sub-sampled layout, the source
    // rows are tight and the plugin is actually present; every failure falls
    // back to the CPU without surfacing an error.
    Image::Mat ConvertImageMatAuto(Image::Mat& src, int dstFormat,
        int& errorCode, std::string& errorMessage,
        bool* usedPlugin = nullptr);

    bool WriteImageFile(const std::string& path, Image::Mat& mat,
        int dstFormat, int& errorCode, std::string& errorMessage);

    // ------------------------------------------------------------------------
    // High-bit-depth (10/12-bit) AVIF output.
    // Samples are interleaved, tightly packed uint16_t, right-aligned to
    // `bits` (0..(1<<bits)-1). Used by the single-image and batch conversion
    // paths when the user picks a >8-bit AVIF output depth.
    // ------------------------------------------------------------------------
    struct HbdSourceData
    {
        std::vector<uint16_t> samples;
        int width = 0;
        int height = 0;
        int channels = 0;       // 3 (RGB) or 4 (RGBA)
        int bits = 0;           // sample range actually stored in `samples`
        int transfer = 1;       // nclx transfer_characteristics (BT.709 default)
        int primaries = 1;      // nclx color_primaries
        int matrix = 1;         // nclx matrix_coefficients
        bool fullRange = true;
        float peakNits = 0.0f;  // HDR: MaxCLL/MDCV peak, 0 = default
        bool hdr = false;       // PQ/HLG transfer
    };

    // Build a high-bit-depth source for `path`. When the source is HEIF/AVIF
    // with >8-bit depth it is decoded with ImageReader::ReadFrame16 into an
    // ImageBuffer plus ImageColorInfo; otherwise `src8` (the 8-bit Mat) is
    // expanded to `targetBits` as BT.709 SDR. `targetBits` is 10 or 12.
    bool BuildHbdSource(const std::string& path, int inFormat,
        Image::Mat& src8, int targetBits, HbdSourceData& out,
        int& errorCode, std::string& errorMessage);

    // Encode `data` as `targetBits`-deep AVIF (path must end in .avif).
    bool WriteHbdImage(const std::string& path, const HbdSourceData& data,
        int targetBits, int& errorCode, std::string& errorMessage);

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
        // 2x/4x upscales prefer the plugin's Anime4K scale op; downscales and
        // an unavailable plugin stay on the CPU (ImageProcess::ScaleImage).
        bool useGpu = true;
        std::string preset = "hq-a";
        int maxTextureMb = 0;
        // Tail switch of the pipeline: after the resize has produced the
        // target-size image, run the plugin's video post chain on its RGBA8
        // copy. The pass is per file, so the cost is one extra sandbox round
        // trip per image. Every stage defaults to OFF; at least one has to be
        // selected for the stage to run.
        bool postEnabled = false;
        int postDenoise = IVP_DENOISE_OFF;   // IVP_DENOISE_*
        int postSharpen = IVP_SHARPEN_OFF;   // IVP_SHARPEN_*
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
    // Batch post-process (plugin POSTPROCESS op).
    //
    // This is the standalone form of the pipeline tail switch: the image keeps
    // its size and only travels through the plugin's video post chain
    // (denoise -> sharpen). It is plugin-only by nature - the op has no CPU
    // counterpart in ImageViewLib - so the UI gates the mode on HasOp() and the
    // worker fails loudly instead of shipping unfiltered output.
    // ------------------------------------------------------------------------
    struct BatchPostSettings
    {
        int inputFormat = Format::IMAGE_FORMAT_JPEG;
        int inputWidth = 320;
        int inputHeight = 240;
        int denoise = IVP_DENOISE_OFF;   // IVP_DENOISE_*
        int sharpen = IVP_SHARPEN_OFF;   // IVP_SHARPEN_OFF / DEBLUR_*
        int maxTextureMb = 0;

        bool HasStage() const;
    };

    struct BatchPostJob
    {
        BatchPostSettings settings;
        std::string inputDir = ".";
        std::string outputDir = ".";
        std::vector<BatchFileItem> items;
        BatchProgress progress;

        // Same guard as the scale job: the list is only valid for the settings
        // it was scanned with.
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
        static void Run(BatchPostJob* job, BatchPostSettings settings);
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

    std::string BuildPostOutputPath(const std::string& inputPath,
        const std::string& outputDir, int format);

} // namespace Application

#endif // IMAGE_JOB_H
