
#ifndef IMGUI_APPLICATION
#define IMGUI_APPLICATION
#include <string>
#include <vector>
namespace Application
{
    typedef enum _APPStatus
    {
        STATUS_UNKOWN,
        STATUS_OK,
        STATUS_QUIT,
        STATUS_CRASH
    }APPStatus;
    typedef struct _AppContext
    {
        bool ShowAppLog = false;
        bool ShowAppNotice = false;
        bool ShowAppColorPicker = false;
        APPStatus AppStatus = STATUS_OK;
        bool ShowStyleEditor = false;
        bool ShowAbout = false;
        bool ShowFormatTrans = false;
        // Other data
        float ShowFontSize;
        bool DisableSections = false;
        std::string openPath;
        std::string LogString;
        std::vector<void*> ImageContext;
    }AppContext;
    static void RenderWindowMenuBarFileOption(AppContext* APPCtx);
    static void RenderWindowMenuBar(AppContext* APPCtx);
    APPStatus RenderUi();
    void CleanUp();
    void Initial();
}; //namespace 
#endif