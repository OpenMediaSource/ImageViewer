#ifndef IMAGEVIEW_APP_IMAGE_LOADER_H
#define IMAGEVIEW_APP_IMAGE_LOADER_H

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "ai_job.h"                           // per-image AI worker + model catalog
#include "image_job.h"                        // shared read/convert/write core
#include "denoise_job.h"                      // per-image denoise worker
#include "deblur_job.h"                       // per-image deblur worker (plugin-only)
#include "scale_job.h"                        // per-image scale worker
#include "rotate_job.h"                       // per-image rotate worker
#include "split_job.h"                        // native multi-frame split worker
#include "imgui_impl_opengl3_loader.h"        // GLuint
#include "image.h"                            // Image::Mat
#include "imagebuffer.h"                      // Image::ImageBuffer (HBD)
#include "imagecolorinfo.h"                   // Image::ImageColorInfo
#include "imageformat.h"                      // Format::IMAGE_FORMAT_*
#include "imagemetadata.h"                    // Image::ImageMetadata
#include "format_scope.h"                     // FormatScope UI filter
#include "zoomableImage/imgui_zoomable_image.h" // ImGuiImage::State

namespace Application
{
    struct AppContext; // fwd: PollAsyncLoads only needs a pointer

    // One decoded native-format frame. The viewer caches at most three of
    // these so prev/next navigation usually switches without re-decoding.
    struct FrameSlot {
        int index = -1;         // 0-based frame index in the file
        Image::Mat image;       // RGBA (or gray) for OpenGL display
        Image::Mat oriImage;    // original native pixel data
    };

    // Result produced by background image loading thread.
    // No OpenGL calls — only CPU-side Mat construction/conversion.
    struct AsyncLoadResult {
        bool success;
        Image::Mat image;      // RGBA for OpenGL display
        Image::Mat oriImage;   // original format data
        int width;
        int height;
        int channels;
        int errorCode;
        std::string errorMessage;
        Image::ImageMetadata metadata;  // parsed EXIF / container metadata
        long long fileMtime = 0;        // last-write time (unix seconds, 0 = unknown)
        Image::ImageBuffer hbd;             // 10/12-bit source (empty for 8-bit)
        Image::ImageColorInfo hbdColor;     // NCLX/HDR metadata for hbd
        // Native multi-frame window: up to three frames starting at
        // frameStart. Empty for ordinary single-frame loads.
        int frameStart = 0;
        std::vector<FrameSlot> frames;
    };

    // Result of a background "Image Trans" job. Written by the worker under
    // the job mutex and copied to ImageContext::fmtTransResult on the main
    // thread by PollFmtTrans().
    struct FmtTransResult {
        bool valid = false;
        bool success = false;
        bool cancelled = false;
        std::string error;
        std::string srcPath;
        std::string outPath;
        int srcFormat = 0;
        int srcWidth = 0;
        int srcHeight = 0;
        int dstFormat = 0;
        int outWidth = 0;
        int outHeight = 0;
        long long srcBytes = -1;
        long long outBytes = -1;
        double elapsedMs = 0.0;
    };

    // Background conversion state. Only the UI thread spawns/joins the
    // thread; the worker only touches this block plus the Mat snapshot.
    struct FmtTransJob {
        std::thread thread;
        std::atomic<bool> running{ false };
        std::atomic<bool> cancel{ false };
        std::atomic<bool> completed{ false };
        std::atomic<int> progress{ 0 };
        std::mutex mutex;
        FmtTransResult result;
        Image::Mat src;
        int dstFormat = 0;
        std::string outPath;
    };

    struct ImageContext
    {
        int imageID;
        std::string path;
        int width = 320;
        int height = 240;
        int channels = 4;
        int format = Format::IMAGE_FORMAT_RGBA;
        unsigned long fileSize = 0;
        long long fileMtime = 0;          // last-write time (unix seconds)
        Image::ImageMetadata metadata;    // parsed EXIF / container metadata
        Image::ImageBuffer hbd;           // 10/12-bit source, empty for 8-bit
        Image::ImageColorInfo hbdColor;   // NCLX/HDR metadata for hbd
        ImGuiImage::State zoomState;
        GLuint textureId = 0;
        GLuint demoTextureId = 0;
        //read image ctrl flags
        bool hasImageLoaded = false;
        bool hasImageChecked = false;
        bool hasImageProbed = false;
        // ImProbe failed: wait for the user to enter width/height/format in
        // the image window menu bar before starting a load.
        bool needsManualSettings = false;
        // Set by the UI when width/height/format changed while a load was
        // running.  PollAsyncLoads drops the stale result instead of
        // overwriting the user's values.
        bool cancelLoad = false;
        // Manual width/height/format passed the raw image size check.
        bool manualSettingsValid = true;
        //image info value
        Image::Mat oriImage;//image original data read from file
        Image::Mat image;
        unsigned char* dataPtr = nullptr;//image data pointer,point to mat.Data()
        std::vector<unsigned char> grayPixelBuffer; //per-image buffer for gray-to-RGBA conversion

        // Async loading state — cross-platform
        bool isLoading = false;
        std::thread loadThread;
        std::atomic<bool> loadComplete{ false };
        AsyncLoadResult loadResult;         // filled by worker thread

        //window ctrl option
        bool imgWindowOpen;
        bool ctrlWindowOpen;
        bool hexWindowOpen;
        bool infoWindowOpen = false;
        bool formatTransOpen;
        bool denoiseOpen;
        bool deblurOpen = false;
        bool scaleOpen;
        bool rotateOpen = false;
        bool splitOpen = false;
        //window initial position (cascaded to avoid overlap)
        ImVec2 initialPos;
        ImVec2 initialSize;
        //maximize / fullscreen state
        bool isMaximized = false;
        bool needsRestore = false;  // set after un-maximize to force pos/size
        ImVec2 savedPos;
        ImVec2 savedSize;
        //window ctrl ui middle value
        int lastSelectedIdx = 0;
        int curSelectedIdx = 0;
        // Format-scope selectors (session-only UI state).
        int formatScope = FORMAT_SCOPE_NORMAL;
        int fmtTransScope = FORMAT_SCOPE_NORMAL;
        int denoiseScope = FORMAT_SCOPE_NORMAL;
        int scaleScope = FORMAT_SCOPE_NORMAL;
        int rotateScope = FORMAT_SCOPE_NORMAL;
        //window output ui middle option
        int curOutIdx = 0;
        int lastOutIdx = 0;
        std::string outDir = ".";
        std::string outFile;
        std::string outFileName;
        bool outFileNameAuto = true;
        int lastFmtTransFormat = -1;
        FmtTransJob fmtTrans;
        FmtTransResult fmtTransResult;
        std::vector<int> supportedFormats;

        // Native multi-frame navigation (raw pixel dumps with >1 frame).
        // frameCount <= 1 means single-frame; the cache holds at most three
        // frames starting at frameBatchStart.
        int frameCount = 0;
        int currentFrame = 0;
        int frameBatchStart = -1;
        int pendingFrame = -1;      // target frame outside the cached window
        std::vector<FrameSlot> frameCache;

        // Per-image denoise settings and worker (Operation > Denoise).
        DenoiseJob denoise;
        DenoiseResult denoiseResult;
        int denoiseAlgorithm = DENOISE_ALGO_AVERAGE;
        int denoiseFormat = 0;  // 0 = same as source
        std::string denoiseOutDir;

        // Per-image deblur settings and worker (Operation > Deblur). The op is
        // plugin-only, so there is no CPU fallback to configure here.
        DeblurJob deblur;
        DeblurResult deblurResult;
        int deblurMode = IVP_DEBLUR_ORIGINAL;   // IVP_DEBLUR_*
        int deblurFormat = 0;                   // 0 = same as source
        std::string deblurOutDir;

        // Per-image AI settings and worker (Operation > AI ...). The grid and
        // the halo are host-side knobs on purpose: the plugin runs one tile per
        // call and knows nothing about the image around it.
        AiJob ai;
        AiResult aiResult;
        bool aiOpen = false;
        int aiOp = IVP_OP_AI_SUPERRES;          // IVP_OP_AI_SUPERRES / _DENOISE
        std::string aiModelId;                  // empty = plugin default
        int aiScale = 0;                        // 0 = model's own factor
        int aiTileSize = 0;                     // interior tile edge, source px (0 = model)
        int aiOverlap = -1;                     // halo, source px (-1 = model, 0 = none)
        int aiBackend = IVP_AI_BACKEND_AUTO;
        int aiPrecision = IVP_AI_PRECISION_AUTO;
        int aiMaxVramMb = 0;                    // 0 = plugin picks its own budget
        int aiFormat = 0;                       // 0 = same as source
        int aiScope = FORMAT_SCOPE_NORMAL;
        std::string aiOutDir;
        // Manifest query runs off the UI thread; the panel renders its snapshot.
        AiModelCatalog aiModels;
        bool aiModelsRequested = false;

        // Per-image scale settings and worker (Operation > Scale).
        ScaleJob scale;
        ScaleResult scaleResult;
        int scaleFactorIndex = 0;   // index into kScaleFactors
        int scaleFormat = 0;        // 0 = same as source
        std::string scaleOutDir;
        // Anime4K controls for 2x/4x upscales.
        std::string scalePreset = "hq-a";
        bool scaleUseGpu = true;

        // Per-image rotate settings and worker (Operation > Rotate). 90/180/
        // 270 are exact pixel remaps that swap the output dimensions; custom
        // angles rotate inside the source-size canvas (CPU only).
        RotateJob rotate;
        RotateResult rotateResult;
        int rotateAngleIndex = 0;   // 0/1/2 = 90/180/270, 3 = custom angle
        float rotateCustomAngle = 45.0f;
        int rotateInterpolation = ROTATE_INTERP_NEAREST;
        int rotateFormat = 0;       // 0 = same as source
        std::string rotateOutDir;

        // Per-image native multi-frame split (Operation > Split Frames).
        // Uses the image's current width/height/format; only files with more
        // than one frame can be split.
        SplitJob split;

        ~ImageContext()
        {
            if (loadThread.joinable())
                loadThread.join();
        }
    };

    // ------------------------------------------------------------------------
    // Per-image "Image Trans" background job. StartFmtTrans snapshots the
    // source Mat and output path, then converts/writes on a worker thread.
    // PollFmtTrans must be called on the UI thread every frame: it joins the
    // finished worker and copies the result into ImageContext::fmtTransResult.
    // DestroyFmtTrans cancels and joins before the context is deleted.
    // ------------------------------------------------------------------------
    void StartFmtTrans(ImageContext* imgCtx, Image::Mat src,
        int dstFormat, const std::string& outPath);
    bool PollFmtTrans(ImageContext* imgCtx);
    void CancelFmtTrans(ImageContext* imgCtx);
    void DestroyFmtTrans(ImageContext* imgCtx);

    // ------------------------------------------------------------------------
    // Background-thread image loader — NO OpenGL calls, NO imgCtx mutation.
    // ------------------------------------------------------------------------
    AsyncLoadResult LoadImageDataAsync(
        std::string path, int width, int height,
        int format, bool allowProbeFallback, unsigned long fileSize,
        int frameStart = 0, int frameBatchCount = 1);

    // Validate manually entered width/height/format against the file size.
    // Normal file formats are not size-checked.
    bool ValidateManualImageSize(const ImageContext* imgCtx);

    // Entry point: dispatch async load if needed. Returns true if image is
    // already loaded and ready to display.
    bool LoadImageData(ImageContext* imgCtx);

    // A failed background load, reported by PollAsyncLoads so the UI layer
    // can show its own notification.
    struct ImageLoadFailure {
        std::string path;
        std::string errorMessage;
    };

    // Per-frame poll: finalize completed async loads on the main thread.
    // Texture upload happens here because it requires an OpenGL context.
    // Returns the loads that failed during this poll.
    std::vector<ImageLoadFailure> PollAsyncLoads(AppContext* appCtx);

    // Reap a finished loader thread before destroying its context.
    void AsyncThreadReap(std::thread& t);
}

#endif
