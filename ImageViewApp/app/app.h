
#ifndef IMGUI_APPLICATION
#define IMGUI_APPLICATION
#include <string>
#include <vector>
#include <bitset>


namespace Application
{
    // Forward declaration — full definition in app.cpp
    struct _ImageContext;

    typedef enum _APPStatus
    {
        STATUS_UNKOWN,
        STATUS_OK,
        STATUS_QUIT,
        STATUS_CRASH
    }APPStatus;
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
    }AppContext;
    static void RenderWindowMenuBarFileOption(AppContext* APPCtx);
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