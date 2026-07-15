
#ifndef IMGUI_APPLICATION
#define IMGUI_APPLICATION
#include <string>
#include <vector>
#include <bitset>
#include <atomic>
#include <mutex>
#include <thread>


namespace Application
{
    // Forward declaration — full definition in app.cpp
    struct _ImageContext;

    typedef enum _APPStatus
    {
        STATUS_UNKNOWN,
        STATUS_OK,
        STATUS_QUIT,
        STATUS_CRASH
    }APPStatus;

    typedef enum _AppMode
    {
        MODE_VIEWER,
        MODE_CONVERT
    }AppMode;
#define MAX_IMAGE_WINDOW_COUNT 32
    typedef struct _AppContext
    {
        bool ShowAppLog = false;
        bool ShowFps = false;
        bool ShowAppNotice = false;
        bool ShowAppColorPicker = false;
        APPStatus AppStatus = STATUS_OK;
        bool ShowStyleEditor = false;
        bool ShowAbout = false;
        // Other data
        float ShowFontSize;
        bool DisableSections = false;
        std::string openPath;
        std::string LogString;
        //image windows ctx and valid slots
        struct _ImageContext* imageContext[MAX_IMAGE_WINDOW_COUNT];
        std::bitset<MAX_IMAGE_WINDOW_COUNT> imageBits;
        // Recent files list (max 10, persisted to recent_files.txt)
        std::vector<std::string> recentFiles;
        static const int MAX_RECENT_FILES = 10;

        // ---- Application mode ----
        AppMode currentMode = MODE_VIEWER;

        // ---- Batch conversion state ----
        std::string batchInputDir;
        std::string batchOutputDir;
        int batchInputFormat = 0; // NsFormat index, set at runtime
        int batchOutputFormat = 0; // NsFormat index, set at runtime
        std::vector<std::string> batchFileList;
        std::vector<bool> batchFileSelected;
        std::atomic<bool> batchRunning{false};
        std::atomic<int> batchProgress{0};  // 0-100
        std::atomic<int> batchCurrent{0};
        std::atomic<int> batchTotal{0};
        int batchSuccessCount = 0;
        int batchFailCount = 0;
        // Format-specific conversion settings
        int jpegQuality = 95;
        int pngCompression = 6;
        int tiffCompression = 0; // 0=None, 1=LZW, 2=Deflate
        int webpQuality = 80;
        std::string batchLog;
        std::mutex batchLogMutex;
        std::thread batchThread;
    }AppContext;
    static void RenderWindowMenuBar(AppContext* APPCtx);
    APPStatus RenderUi();
    void CleanUp();
    void Initial();
    // Drag-and-drop and recent files
    void OpenImageFiles(const std::vector<std::string>& paths);
    void HandleDropFiles(const std::vector<std::string>& paths);
    static void OpenImageFile(AppContext* APPCtx, const std::string& filePath);
    static void AddToRecentFiles(AppContext* APPCtx, const std::string& filePath);
    static void LoadRecentFiles(AppContext* APPCtx);
    static void SaveRecentFiles(const AppContext* APPCtx);
}; //namespace
#endif