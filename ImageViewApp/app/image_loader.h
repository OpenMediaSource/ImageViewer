#ifndef IMAGEVIEW_APP_IMAGE_LOADER_H
#define IMAGEVIEW_APP_IMAGE_LOADER_H

#include <atomic>
#include <string>
#include <thread>
#include <vector>

#include "imgui_impl_opengl3_loader.h"        // GLuint
#include "image.h"                            // Image::Mat
#include "imageformat.h"                      // Format::IMAGE_FORMAT_*
#include "zoomableImage/imgui_zoomable_image.h" // ImGuiImage::State

namespace Application
{
    struct AppContext; // fwd: PollAsyncLoads only needs a pointer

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
    };

    struct ImageContext
    {
        int imageID;
        std::string path;
        int width = 320;
        int height = 240;
        int channels = 4;
        int format = Format::IMAGE_FORMAT_RGBA;
        unsigned long fileSize;
        ImGuiImage::State zoomState;
        GLuint textureId = 0;
        GLuint demoTextureId = 0;
        //read image ctrl flags
        bool hasImageLoaded = false;
        bool hasImageChecked = false;
        bool hasImageProbed = false;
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
        bool formatTransOpen;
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
        //window output ui middle option
        int curOutIdx = 0;
        int lastOutIdx = 0;
        std::string outDir = ".";
        std::string outFile = ".\\output.bin";
        std::vector<int> supportedFormats;
    };

    // ------------------------------------------------------------------------
    // Shared synchronous read/convert/write core.
    // Used by the async viewer loader, the per-image "Image Trans" action,
    // the batch converter and the compare window. Safe to call from workers.
    // ------------------------------------------------------------------------
    Image::Mat ReadSourceImage(const std::string& path,
        int inFormat, int width, int height, unsigned long expectedFileSize,
        int& errorCode, std::string& errorMessage);

    Image::Mat ConvertImageMat(Image::Mat& src, int dstFormat,
        int& errorCode, std::string& errorMessage);

    bool WriteImageFile(const std::string& path, Image::Mat& mat,
        int dstFormat, int& errorCode, std::string& errorMessage);

    // ------------------------------------------------------------------------
    // Background-thread image loader — NO OpenGL calls, NO imgCtx mutation.
    // ------------------------------------------------------------------------
    AsyncLoadResult LoadImageDataAsync(
        std::string path, int width, int height,
        int format, bool hasProbed, unsigned long fileSize);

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
