
#ifndef IMGUI_APPLICATION
#define IMGUI_APPLICATION
#include <string>
#include <vector>
#include <bitset>
#include <atomic>
#include <mutex>
#include <thread>

namespace NsImage { class Mat; }   // fwd: compare-window data bridge below

namespace Application
{
    // Forward declaration — full definition in app.cpp
    struct _ImageContext;
    struct _BatchContext;
    // Forward declaration — full definition in compare.cpp
    struct CompareContext;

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
        MODE_CONVERT,
        MODE_COMPARE
    }AppMode;
#define MAX_IMAGE_WINDOW_COUNT 32
    typedef struct _AppContext
    {
        bool ShowAppLog = false;
        bool ShowFps = false;
        bool ShowAppNotice = false;
        bool ShowAppColorPicker = false;
        bool EnableLogToFile = false;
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

        struct _BatchContext* batchContext;

        // Image Compare window state (nullptr while closed; see compare.cpp)
        struct CompareContext* compareCtx = nullptr;

        // Formats the app may present. supportedFormats == decodable formats
        // (used for input/format selectors); writableFormats == encodable
        // formats (used for the conversion output dropdowns).
        std::vector<int> supportedFormats;
        std::vector<int> writableFormats;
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