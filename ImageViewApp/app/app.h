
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
    struct BatchPostContext;
    struct BatchRenameContext;
    // Forward declaration — full definition in compare.cpp
    struct CompareContext;
    // Forward declarations — full definitions in superres.cpp / restore.cpp
    struct SuperResContext;
    struct RestoreContext;
    // Forward declarations — full definitions in batch_watermark.cpp /
    // sdr2hdr.cpp / hdr2sdr.cpp
    struct BatchWatermarkContext;
    struct Sdr2HdrContext;
    struct Hdr2SdrContext;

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
        MODE_BATCH_POST,
        MODE_BATCH_RENAME,
        MODE_BATCH_WATERMARK,
        MODE_SUPER_RES,
        MODE_RESTORE,
        MODE_SDR2HDR,
        MODE_HDR2SDR
    };

    // Overall UI theme (Settings > Background). Persisted as theme=...
    // in appConfig.txt — see LoadConfig/SaveConfig in app.cpp.
    enum AppTheme
    {
        THEME_DARK,
        THEME_LIGHT,
        THEME_CLASSIC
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
        AppTheme theme = THEME_DARK;
        bool showStyleEditor = false;
        bool showAbout = false;
        // Other data
        float showFontSize;
        bool disableSections = false;
        std::string openPath;
        //image windows ctx and valid slots
        ImageContext* imageContext[MAX_IMAGE_WINDOW_COUNT];
        std::bitset<MAX_IMAGE_WINDOW_COUNT> imageBits;
        // Recent files list (max 10, persisted to appConfig.txt as recent= keys)
        std::vector<std::string> recentFiles;
        static const int kMaxRecentFiles = 10;

        // ---- Application mode ----
        AppMode currentMode = MODE_VIEWER;

        BatchContext* batchContext = nullptr;
        BatchScaleContext* batchScaleContext = nullptr;
        BatchPostContext* batchPostContext = nullptr;
        BatchRenameContext* batchRenameContext = nullptr;
        BatchWatermarkContext* batchWatermarkContext = nullptr;

        // Image Compare window state (nullptr while closed; see compare.cpp)
        struct CompareContext* compareCtx = nullptr;

        // Plugin-backed single-image modes (out-of-process GPU plugin).
        SuperResContext* superResContext = nullptr;
        RestoreContext* restoreContext = nullptr;
        Sdr2HdrContext* sdr2hdrContext = nullptr;
        Hdr2SdrContext* hdr2sdrContext = nullptr;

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
    // Current UI theme (queried by main.cpp for the GL clear color)
    AppTheme GetTheme();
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
    // Same as HandleDropFiles, but with the drop point in window coordinates.
    // Compare mode uses it to route a single file to the pane under the cursor.
    void HandleDropFiles(const std::vector<std::string>& paths,
        float dropX, float dropY);
    static void OpenImageFile(AppContext* appCtx, const std::string& filePath);
    static void AddToRecentFiles(AppContext* appCtx, const std::string& filePath);
}; //namespace
#endif