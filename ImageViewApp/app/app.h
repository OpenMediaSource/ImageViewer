
#ifndef IMGUI_APPLICATION
#define IMGUI_APPLICATION
#include <string>
#include <vector>
#include <bitset>
#include <atomic>
#include <mutex>
#include <thread>

namespace Image { class Mat; }   // fwd: compare-window data bridge below

namespace Application
{
    // Forward declaration — full definition in app.cpp
    struct ImageContext;
    struct BatchContext;
    // Forward declaration — full definition in compare.cpp
    struct CompareContext;

    enum AppStatus
    {
        STATUS_UNKNOWN,
        STATUS_OK,
        STATUS_QUIT,
        STATUS_CRASH
    };

    enum AppMode
    {
        MODE_VIEWER,
        MODE_CONVERT,
        MODE_COMPARE
    };
#define MAX_IMAGE_WINDOW_COUNT 32
    struct AppContext
    {
        bool showAppLog = false;
        bool showFps = false;
        bool showAppNotice = false;
        bool showAppColorPicker = false;
        bool enableLogToFile = false;
        AppStatus appStatus = STATUS_OK;
        bool showStyleEditor = false;
        bool showAbout = false;
        // Other data
        float showFontSize;
        bool disableSections = false;
        std::string openPath;
        std::string logString;
        //image windows ctx and valid slots
        ImageContext* imageContext[MAX_IMAGE_WINDOW_COUNT];
        std::bitset<MAX_IMAGE_WINDOW_COUNT> imageBits;
        // Recent files list (max 10, persisted to recentFiles.txt)
        std::vector<std::string> recentFiles;
        static const int kMaxRecentFiles = 10;

        // ---- Application mode ----
        AppMode currentMode = MODE_VIEWER;

        BatchContext* batchContext;

        // Image Compare window state (nullptr while closed; see compare.cpp)
        struct CompareContext* compareCtx = nullptr;

        // Formats the app may present. supportedFormats == decodable formats
        // (used for input/format selectors); writableFormats == encodable
        // formats (used for the conversion output dropdowns).
        std::vector<int> supportedFormats;
        std::vector<int> writableFormats;
    };
    static void RenderWindowMenuBar(AppContext* appCtx);
    AppStatus RenderUi();
    void CleanUp();
    void Initialize();
    // Drag-and-drop and recent files
    void OpenImageFiles(const std::vector<std::string>& paths);
    void HandleDropFiles(const std::vector<std::string>& paths);
    static void OpenImageFile(AppContext* appCtx, const std::string& filePath);
    static void AddToRecentFiles(AppContext* appCtx, const std::string& filePath);
    static void LoadRecentFiles(AppContext* appCtx);
    static void SaveRecentFiles(const AppContext* appCtx);
}; //namespace
#endif