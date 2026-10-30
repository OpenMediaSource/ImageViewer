
#ifndef IMGUI_APPLICATION
#define IMGUI_APPLICATION
#include <string>
#include <vector>
#include <bitset>

namespace Image { class Mat; }   // fwd: compare-window data bridge below

namespace Application
{
    // Forward declaration — full definition in app.cpp
    struct ImageContext;
    struct BatchContext;
    struct BatchScaleContext;
    // Forward declaration — full definition in superres.h
    struct SuperResContext;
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
        MODE_COMPARE,
        MODE_BATCH_FMTTRANS,
        MODE_BATCH_SCALE,
        MODE_SUPER_RES
    };
#define MAX_IMAGE_WINDOW_COUNT 32
    struct AppContext
    {
        bool showFps = false;
        bool showAppNotice = false;
        bool showAppColorPicker = false;
        bool enableLogToFile = false;
        // Performance monitoring (perfstat): stats collection toggle,
        // stats window visibility, Perfetto/Chrome JSON trace recording.
        bool perfStats = false;
        bool showPerf = false;
        bool perfTraceRec = false;
        AppStatus appStatus = STATUS_OK;
        bool showStyleEditor = false;
        bool showAbout = false;
        // Other data
        float showFontSize;
        bool disableSections = false;
        std::string openPath;
        //image windows ctx and valid slots
        ImageContext* imageContext[MAX_IMAGE_WINDOW_COUNT];
        std::bitset<MAX_IMAGE_WINDOW_COUNT> imageBits;
        // Recent files list (max 10, persisted to recentFiles.txt)
        std::vector<std::string> recentFiles;
        static const int kMaxRecentFiles = 10;

        // ---- Application mode ----
        AppMode currentMode = MODE_VIEWER;

        BatchContext* batchContext = nullptr;
        BatchScaleContext* batchScaleContext = nullptr;
        SuperResContext* superResContext = nullptr;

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
    // Shared UI/file helpers (defined in app.cpp, also used by the batch modes)
    void HelpMarker(const char* desc);
    const char* FormatCapabilitySuffix(int format);
    std::vector<std::string> ScanDirectoryForImages(const std::string& dirPath);
    std::vector<std::string> ScanDirectoryByExtensions(
        const std::string& dirPath, const std::vector<std::string>& extensions);
    bool IsDirectoryPath(const std::string& path);
    // Drag-and-drop and recent files
    void OpenImageFiles(const std::vector<std::string>& paths);
    void HandleDropFiles(const std::vector<std::string>& paths);
    static void OpenImageFile(AppContext* appCtx, const std::string& filePath);
    static void AddToRecentFiles(AppContext* appCtx, const std::string& filePath);
    static void LoadRecentFiles(AppContext* appCtx);
    static void SaveRecentFiles(const AppContext* appCtx);
}; //namespace
#endif