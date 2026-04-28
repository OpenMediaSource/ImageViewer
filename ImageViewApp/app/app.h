
#ifndef IMGUI_APPLICATION
#define IMGUI_APPLICATION
#include <string>
namespace Application
{
    typedef struct _AppContext
    {
        // Examples Apps (accessible from the "Examples" menu)
        bool ShowMainMenuBar = false;
        bool ShowAppAssetsBrowser = false;
        bool ShowAppConsole = false;
        bool ShowAppCustomRendering = false;
        bool ShowAppDocuments = false;
        bool ShowAppDockSpace = false;
        bool ShowAppLog = true;
        bool ShowAppLayout = false;
        bool ShowAppPropertyEditor = false;
        bool ShowAppSimpleOverlay = false;
        bool ShowAppAutoResize = false;
        bool ShowAppConstrainedResize = false;
        bool ShowAppFullscreen = false;
        bool ShowAppLongText = false;
        bool ShowAppWindowTitles = false;

        // Dear ImGui Tools (accessible from the "Tools" menu)
        bool ShowMetrics = false;
        bool ShowDebugLog = false;
        bool ShowIDStackTool = false;
        bool ShowStyleEditor = false;
        bool ShowAbout = false;
        // Other data
        bool DisableSections = false;
        std::string openPath;
    }AppContext;
    static void RenderWindowMenuBarFileOption(AppContext* APPCtx);
    static void RenderWindowMenuBar(AppContext* APPCtx);
    void RenderUi();
}; //namespace 
#endif