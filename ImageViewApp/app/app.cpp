#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS
#endif

#define IMGUI_DEFINE_MATH_OPERATORS
#include "imgui.h"
#ifndef IMGUI_DISABLE
#include "imgui_internal.h"
// System includes
#include <ctype.h>          // toupper
#include <limits.h>         // INT_MIN, INT_MAX
#include <math.h>           // sqrtf, powf, cosf, sinf, floorf, ceilf
#include <stdio.h>          // vsnprintf, sscanf, printf
#include <stdlib.h>         // NULL, malloc, free, atoi
#include <stdint.h>         // intptr_t
#if !defined(_MSC_VER) || _MSC_VER >= 1800
#include <inttypes.h>       // PRId64/PRIu64, not avail in some MinGW headers.
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten/version.h>     // __EMSCRIPTEN_MAJOR__ etc.
#endif

// Visual Studio warnings
#ifdef _MSC_VER
#pragma warning (disable: 4127)     // condition expression is constant
#pragma warning (disable: 4996)     // 'This function or variable may be unsafe': strcpy, strdup, sprintf, vsnprintf, sscanf, fopen
#pragma warning (disable: 26451)    // [Static Analyzer] Arithmetic overflow : Using operator 'xxx' on a 4 byte value and then casting the result to an 8 byte value. Cast the value to the wider type before calling operator 'xxx' to avoid overflow(io.2).
#endif

// Clang/GCC warnings with -Weverything
#if defined(__clang__)
#if __has_warning("-Wunknown-warning-option")
#pragma clang diagnostic ignored "-Wunknown-warning-option"         // warning: unknown warning group 'xxx'                     // not all warnings are known by all Clang versions and they tend to be rename-happy.. so ignoring warnings triggers new warnings on some configuration. Great!
#endif
#pragma clang diagnostic ignored "-Wunknown-pragmas"                // warning: unknown warning group 'xxx'
#pragma clang diagnostic ignored "-Wold-style-cast"                 // warning: use of old-style cast                           // yes, they are more terse.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"        // warning: 'xx' is deprecated: The POSIX name for this..   // for strdup used in demo code (so user can copy & paste the code)
#pragma clang diagnostic ignored "-Wint-to-void-pointer-cast"       // warning: cast to 'void *' from smaller integer type
#pragma clang diagnostic ignored "-Wformat"                         // warning: format specifies type 'int' but the argument has type 'unsigned int'
#pragma clang diagnostic ignored "-Wformat-security"                // warning: format string is not a string literal
#pragma clang diagnostic ignored "-Wexit-time-destructors"          // warning: declaration requires an exit-time destructor    // exit-time destruction order is undefined. if MemFree() leads to users code that has been disabled before exit it might cause problems. ImGui coding style welcomes static/globals.
#pragma clang diagnostic ignored "-Wunused-macros"                  // warning: macro is not used                               // we define snprintf/vsnprintf on Windows so they are available, but not always used.
#pragma clang diagnostic ignored "-Wzero-as-null-pointer-constant"  // warning: zero as null pointer constant                   // some standard header variations use #define NULL 0
#pragma clang diagnostic ignored "-Wdouble-promotion"               // warning: implicit conversion from 'float' to 'double' when passing argument to function  // using printf() is a misery with this as C++ va_arg ellipsis changes float to double.
#pragma clang diagnostic ignored "-Wreserved-id-macro"              // warning: macro name is a reserved identifier
#pragma clang diagnostic ignored "-Wimplicit-int-float-conversion"  // warning: implicit conversion from 'xxx' to 'float' may lose precision
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"            // warning: 'xxx' is an unsafe pointer used for buffer access
#pragma clang diagnostic ignored "-Wswitch-default"                 // warning: 'switch' missing 'default' label
#elif defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wpragmas"                          // warning: unknown option after '#pragma GCC diagnostic' kind
#pragma GCC diagnostic ignored "-Wfloat-equal"                      // warning: comparing floating-point with '==' or '!=' is unsafe
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"              // warning: cast to pointer from integer of different size
#pragma GCC diagnostic ignored "-Wformat"                           // warning: format '%p' expects argument of type 'int'/'void*', but argument X has type 'unsigned int'/'ImGuiWindow*'
#pragma GCC diagnostic ignored "-Wformat-security"                  // warning: format string is not a string literal (potentially insecure)
#pragma GCC diagnostic ignored "-Wdouble-promotion"                 // warning: implicit conversion from 'float' to 'double' when passing argument to function
#pragma GCC diagnostic ignored "-Wconversion"                       // warning: conversion to 'xxxx' from 'xxxx' may alter its value
#pragma GCC diagnostic ignored "-Wmisleading-indentation"           // [__GNUC__ >= 6] warning: this 'if' clause does not guard this statement      // GCC 6.0+ only. See #883 on GitHub.
#pragma GCC diagnostic ignored "-Wstrict-overflow"                  // warning: assuming signed overflow does not occur when simplifying division / ..when changing X +- C1 cmp C2 to X cmp C2 -+ C1
#pragma GCC diagnostic ignored "-Wcast-qual"                        // warning: cast from type 'const xxxx *' to type 'xxxx *' casts away qualifiers
#endif

// Play it nice with Windows users (Update: May 2018, Notepad now supports Unix-style carriage returns!)
#ifdef _WIN32
#define IM_NEWLINE  "\r\n"
#else
#define IM_NEWLINE  "\n"
#endif

// Helpers
#if defined(_MSC_VER) && !defined(snprintf)
#define snprintf    _snprintf
#endif
#if defined(_MSC_VER) && !defined(vsnprintf)
#define vsnprintf   _vsnprintf
#endif

// Format specifiers for 64-bit values (hasn't been decently standardized before VS2013)
#if !defined(PRId64) && defined(_MSC_VER)
#define PRId64 "I64d"
#define PRIu64 "I64u"
#elif !defined(PRId64)
#define PRId64 "lld"
#define PRIu64 "llu"
#endif

// Helpers macros
// We normally try to not use many helpers in imgui_demo.cpp in order to make code easier to copy and paste,
// but making an exception here as those are largely simplifying code...
// In other imgui sources we can use nicer internal functions from imgui_internal.h (ImMin/ImMax) but not in the demo.
#define IM_MIN(A, B)            (((A) < (B)) ? (A) : (B))
#define IM_MAX(A, B)            (((A) >= (B)) ? (A) : (B))
#define IM_CLAMP(V, MN, MX)     ((V) < (MN) ? (MN) : (V) > (MX) ? (MX) : (V))

// Enforce cdecl calling convention for functions called by the standard library,
// in case compilation settings changed the default to e.g. __vectorcall
#ifndef IMGUI_CDECL
#ifdef _MSC_VER
#define IMGUI_CDECL __cdecl
#else
#define IMGUI_CDECL
#endif
#endif

// Helper to wire demo markers located in code to an interactive browser (e.g. https://pthom.github.io/imgui_explorer)
#if IMGUI_VERSION_NUM >= 19263
namespace ImGui { extern IMGUI_API void DemoMarker(const char* file, int line, const char* section); }
#define IMGUI_APP_MARKER(section)  do { ImGui::DemoMarker("app.cpp", __LINE__, section); } while (0)
#endif
#include "imgui_impl_opengl3.h"
#include "app.h"

#include "image.h"
#include "imageformat.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"
#include "zoomableImage/imgui_zoomable_image.h"
#include "memoryEditor/imgui_memory_editor.h"
#include "imgInspect/imgInspect.h"
#include "imGuiNotify/imgui_notify.h"
#include "imGuiNotify/tahoma.h"

#include <iostream>

namespace Application
{
    struct AppLog
    {
        ImGuiTextBuffer     Buf;
        ImGuiTextFilter     Filter;
        ImVector<int>       LineOffsets; // Index to lines offset. We maintain this with AddLog() calls.
        bool                AutoScroll;  // Keep scrolling if already at the bottom.

        AppLog()
        {
            AutoScroll = true;
            Clear();
        }

        void Clear()
        {
            Buf.clear();
            LineOffsets.clear();
            LineOffsets.push_back(0);
        }

        void AddLog(const char* fmt, ...) IM_FMTARGS(2)
        {
            int old_size = Buf.size();
            va_list args;
            va_start(args, fmt);
            Buf.appendfv(fmt, args);
            va_end(args);
            for (int new_size = Buf.size(); old_size < new_size; old_size++)
                if (Buf[old_size] == '\n')
                    LineOffsets.push_back(old_size + 1);
        }

        void Draw(const char* title, bool* p_open = NULL)
        {
            if (!ImGui::Begin(title, p_open))
            {
                ImGui::End();
                return;
            }

            // Options menu
            if (ImGui::BeginPopup("Options"))
            {
                ImGui::Checkbox("Auto-scroll", &AutoScroll);
                ImGui::EndPopup();
            }

            // Main window
            if (ImGui::Button("Options"))
                ImGui::OpenPopup("Options");
            ImGui::SameLine();
            bool clear = ImGui::Button("Clear");
            ImGui::SameLine();
            bool copy = ImGui::Button("Copy");
            ImGui::SameLine();
            Filter.Draw("Filter", -100.0f);

            ImGui::Separator();

            if (ImGui::BeginChild("scrolling", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
            {
                if (clear)
                    Clear();
                if (copy)
                    ImGui::LogToClipboard();

                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
                const char* buf = Buf.begin();
                const char* buf_end = Buf.end();
                if (Filter.IsActive())
                {
                    // In this example we don't use the clipper when Filter is enabled.
                    // This is because we don't have random access to the result of our filter.
                    // A real application processing logs with ten of thousands of entries may want to store the result of
                    // search/filter.. especially if the filtering function is not trivial (e.g. reg-exp).
                    for (int line_no = 0; line_no < LineOffsets.Size; line_no++)
                    {
                        const char* line_start = buf + LineOffsets[line_no];
                        const char* line_end = (line_no + 1 < LineOffsets.Size) ? (buf + LineOffsets[line_no + 1] - 1) : buf_end;
                        if (Filter.PassFilter(line_start, line_end))
                            ImGui::TextUnformatted(line_start, line_end);
                    }
                }
                else
                {
                    // The simplest and easy way to display the entire buffer:
                    //   ImGui::TextUnformatted(buf_begin, buf_end);
                    // And it'll just work. TextUnformatted() has specialization for large blob of text and will fast-forward
                    // to skip non-visible lines. Here we instead demonstrate using the clipper to only process lines that are
                    // within the visible area.
                    // If you have tens of thousands of items and their processing cost is non-negligible, coarse clipping them
                    // on your side is recommended. Using ImGuiListClipper requires
                    // - A) random access into your data
                    // - B) items all being the  same height,
                    // both of which we can handle since we have an array pointing to the beginning of each line of text.
                    // When using the filter (in the block of code above) we don't have random access into the data to display
                    // anymore, which is why we don't use the clipper. Storing or skimming through the search result would make
                    // it possible (and would be recommended if you want to search through tens of thousands of entries).
                    ImGuiListClipper clipper;
                    clipper.Begin(LineOffsets.Size);
                    while (clipper.Step())
                    {
                        for (int line_no = clipper.DisplayStart; line_no < clipper.DisplayEnd; line_no++)
                        {
                            const char* line_start = buf + LineOffsets[line_no];
                            const char* line_end = (line_no + 1 < LineOffsets.Size) ? (buf + LineOffsets[line_no + 1] - 1) : buf_end;
                            ImGui::TextUnformatted(line_start, line_end);
                        }
                    }
                    clipper.End();
                }
                ImGui::PopStyleVar();

                // Keep up at the bottom of the scroll region if we were already at the bottom at the beginning of the frame.
                // Using a scrollbar or mouse-wheel will take away from the bottom edge.
                if (AutoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
                    ImGui::SetScrollHereY(1.0f);
            }
            ImGui::EndChild();
            ImGui::End();
        }
    };
    struct AppNotice
    {
        std::string noticeStr = "";
        void Insert(const char* content)
        {
            noticeStr += std::string(content);
        }
        void Draw(const char* title, ImGuiToastType type, int duration)
        {
            if (noticeStr.empty())
                return;
            ImGui::SetNextWindowPos({ 50, 50 }, ImGuiCond_Once);
            ImGui::SetNextWindowSize({ 550, 550 }, ImGuiCond_Once);
            ImGuiToast toast(type, duration);
            toast.set_title(title);
            toast.set_content(noticeStr.c_str());
            ImGui::InsertNotification(toast);
            // Render toasts on top of everything, at the end of your code!
            // You should push style vars here
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 5.f);
            ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(43.f / 255.f, 43.f / 255.f, 43.f / 255.f, 100.f / 255.f));
            ImGui::RenderNotifications();
            ImGui::PopStyleVar(1); // Don't forget to Pop()
            ImGui::PopStyleColor(1);
            noticeStr.clear();
        }
    };
    typedef struct _ImageContext
    {
        std::string path;
        int width = 320;
        int height = 240;
        int format = IMAGE_FORMAT_RGBA;
        ImGuiImage::State zoomState;
        GLuint textureId;
        AppLog log;
        bool imgWindowOpen;
        bool ctrlWindowOpen;
        bool hexWindowOpen;
        bool noImageSettings;
    }ImageContext;
    static void HelpMarker(const char* desc)
    {
        ImGui::TextDisabled("(?)");
        if (ImGui::BeginItemTooltip())
        {
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
            ImGui::TextUnformatted(desc);
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }
    // Demonstrate creating a simple log window with basic filtering.
    static void RenderShowAppLog(AppContext* appCtx)
    {
        ImageContext* imgCtx=static_cast<ImageContext*>(appCtx->ImageContext);
        AppLog& log =imgCtx->log;
        // For the demo: add a debug button _BEFORE_ the normal log window contents
        // We take advantage of a rarely used feature: multiple calls to Begin()/End() are appending to the _same_ window.
        // Most of the contents of the window will be added by the log.Draw() call.
        ImGui::SetNextWindowSize(ImVec2(500, 400), ImGuiCond_FirstUseEver);
        ImGui::Begin("Debug: Log");
        IMGUI_APP_MARKER("Debug/Log");
        if (ImGui::SmallButton("[Debug] Add 5 entries"))
        {
            static int counter = 0;
            const char* categories[3] = { "info", "warn", "error" };
            const char* words[] = { "Bumfuzzled", "Cattywampus", "Snickersnee", "Abibliophobia", "Absquatulate", "Nincompoop", "Pauciloquent" };
            for (int n = 0; n < 5; n++)
            {
                const char* category = categories[counter % IM_COUNTOF(categories)];
                const char* word = words[counter % IM_COUNTOF(words)];
                log.AddLog("[%05d] [%s] Hello, current time is %.1f, here's a word: '%s'\n",
                    ImGui::GetFrameCount(), category, ImGui::GetTime(), word);
                counter++;
            }
        }
        ImGui::End();

        // Actually call in the regular Log helper (which will Begin() into the same window as we just did)
        log.Draw("Debug: Log");
    }

    static void RenderWindowMenuBar(AppContext* APPCtx)
    {
        if (ImGui::BeginMainMenuBar())
        {
            if (ImGui::BeginMenu("File"))
            {
                IMGUI_APP_MARKER("Menu/File");
                //RenderWindowMenuBarFileOption(APPCtx);
                if (ImGui::MenuItem("Open", "Ctrl+O"))
                {
                    IGFD::FileDialogConfig config;
                    config.path = ".";
                    ImGuiFileDialog::Instance()->OpenDialog("ChooseFileDlgKey", "Choose File", ".cpp,.h,.hpp", config);
                }
                if (ImGui::MenuItem("Save", "Ctrl+S")) {}
                if (ImGui::MenuItem("Save As..")) {}
                ImGui::Separator();
                if (ImGui::MenuItem("Quit", "Alt+F4")) {
                    APPCtx->AppStatus = APPStatus::STATUS_QUIT;
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Settings"))
            {
                IMGUI_APP_MARKER("Menu/Settings");
                //RenderWindowMenuBarFileOption(APPCtx);
                if (ImGui::BeginMenu("DebugLog"))
                {
                    ImGui::MenuItem("Enable","", &APPCtx->ShowAppLog);
                    ImGui::EndMenu();
                }
                ImGui::Separator();
                if (ImGui::BeginMenu("Background"))
                {
                    IMGUI_APP_MARKER("Memu/Background");
                    float sz = ImGui::GetTextLineHeight();
                    for (int i = 0; i < ImGuiCol_COUNT; i++)
                    {
                        const char* name = ImGui::GetStyleColorName((ImGuiCol)i);
                        ImVec2 p = ImGui::GetCursorScreenPos();
                        ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + sz, p.y + sz), ImGui::GetColorU32((ImGuiCol)i));
                        ImGui::Dummy(ImVec2(sz, sz));
                        ImGui::SameLine();
                        ImGui::MenuItem(name);
                    }
                    ImGui::EndMenu();
                }
                ImGui::EndMenu();
            }
            ImGui::EndMainMenuBar();
        }
        // display
        if (ImGuiFileDialog::Instance()->Display("ChooseFileDlgKey")) {
            if (ImGuiFileDialog::Instance()->IsOk()) { // action if OK
                std::string filePathName = ImGuiFileDialog::Instance()->GetFilePathName();
                std::string filePath = ImGuiFileDialog::Instance()->GetCurrentPath();
                APPCtx->openPath = filePathName + "\\" + filePath;
                // action
            }
            // close
            ImGuiFileDialog::Instance()->Close();
        }
    }
    static void RenderImageSettingWindow(AppContext* APPCtx)
    {
        ImageContext* imgCtx = static_cast<ImageContext*>(APPCtx->ImageContext);
        ImGui::Begin("Settings Window");
        IMGUI_APP_MARKER("Image/Settings");
        static char w_str[128] = "";
        static char h_str[128] = "";
        if(!imgCtx->noImageSettings)
        {
            sprintf(w_str,"%d",imgCtx->width);
            sprintf(h_str,"%d",imgCtx->height);
        }
        ImGui::InputTextWithHint("width", "enter width here", w_str, IM_COUNTOF(w_str));
        ImGui::SameLine(); HelpMarker(
            "image width here\n");
        ImGui::InputTextWithHint("height", "enter height here", h_str, IM_COUNTOF(h_str));
        ImGui::SameLine(); HelpMarker(
            "image height here\n");
        static ImGuiComboFlags flags = 0;
        flags &= ~(ImGuiComboFlags_HeightMask_ & ~ImGuiComboFlags_HeightRegular);
        std::vector<ImgFormat> items = querySupportFormats();
        static int item_selected_idx = 0; // Here we store our selection data as an index.
        // Pass in the preview value visible before opening the combo (it could technically be different contents or not pulled from items[])
        std::string combo_preview_value = mapFormatToString(items[item_selected_idx]);
        if(!imgCtx->noImageSettings)
        {
            combo_preview_value = mapFormatToString(imgCtx->format);
        }
        {
            ImGui::BeginCombo("format", combo_preview_value.c_str(), flags);
            ImGui::SameLine(); HelpMarker("image format here\n");
            for (int n = 0; n < items.size(); n++)
            {
                const bool is_selected = (item_selected_idx == n);
                std::string str = mapFormatToString(items[n]);
                if (ImGui::Selectable(str.c_str(), is_selected))
                    item_selected_idx = n;

                // Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
                if (is_selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        if (imgCtx->noImageSettings)
        {
            if (strlen(w_str))
                imgCtx->width = atoi(w_str);
            if (strlen(h_str))
                imgCtx->height = atoi(h_str);
            imgCtx->format = items[item_selected_idx];
            imgCtx->noImageSettings = true;
        }
        ImGui::End();
    }

    static unsigned char* LoadImageData(ImageContext* imgCtx)
    {
        unsigned char* data = NULL;
        if (!imgCtx->noImageSettings)
        {
            bool readSuccess = false;
            NsImage::Mat mat = NsImage::ImRead(imgCtx->path);
            if (mat.cols() == 0 || mat.rows() == 0)
            {
                readSuccess = false;
            }
            else
            {
                readSuccess = true;
                imgCtx->width = mat.cols();
                imgCtx->height = mat.rows();
                data = mat.data();
            }
            if (readSuccess == false)
            {
                NsImage::Mat mat = NsImage::ImRead(imgCtx->path, imgCtx->width, imgCtx->height, imgCtx->format);
                if (mat.cols() == 0 || mat.rows() == 0)
                {
                    readSuccess = false;
                }
                else
                {
                    data = mat.data();
                }
            }
            if (readSuccess == false)
            {
                imgCtx->noImageSettings = false;
            }
        }
        if (imgCtx->noImageSettings)
        {
            NsImage::Mat mat = NsImage::ImRead(imgCtx->path);
            if (mat.cols() == 0 || mat.rows() == 0)
            {
                imgCtx->noImageSettings = true;
            }
        }
        return data;
    }
    static void RenderImageWindow(AppContext* APPCtx)
    {
        ImageContext* imgCtx = static_cast<ImageContext*>(APPCtx->ImageContext);
        RenderImageSettingWindow(APPCtx);
        unsigned char* dataPtr = LoadImageData(imgCtx);
        const size_t width = imgCtx->width, height = imgCtx->height;
        if (imgCtx->noImageSettings)
        {
            // make checkerboard pattern
            const size_t checkerSize = 20;
            std::vector<uint8_t> data(width * height * 4);
            for (size_t y = 0; y < height; ++y)
            {
                uint8_t* row = &data[y * width * 4];
                for (size_t x = 0; x < width; ++x)
                {
                    const bool isWhite = ((x / checkerSize) % 2) == ((y / checkerSize) % 2);
                    row[x * 4 + 0] = isWhite ? 200 : 50;
                    row[x * 4 + 1] = isWhite ? 200 : 50;
                    row[x * 4 + 2] = isWhite ? 200 : 50;
                    row[x * 4 + 3] = 255;
                }
            }
            dataPtr = data.data();
        }
        else
        {

        }
        // Our state
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        ImGuiImage::State& zoomState = imgCtx->zoomState;
        zoomState.textureSize = ImVec2(width, height);
        GLuint& textureId = imgCtx->textureId;

        ImVec4 clearColor{ 0.45f, 0.55f, 0.60f, 1.00f };
        ImVec2 displaySize{ 0, 0 };
        // Create an OpenGL texture

            // Initialize OpenGL texture
        glGenTextures(1, &textureId);
        glBindTexture(GL_TEXTURE_2D, textureId);

        // Set texture parameters
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

        // Upload image data to texture
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA,
            static_cast<GLsizei>(width),
            static_cast<GLsizei>(height),
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
           dataPtr);

        // Unbind texture
        glBindTexture(GL_TEXTURE_2D, 0);

        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 imageWindowPos = ImVec2(frameSize.x * 0.1f, frameSize.y * 0.1f);
        ImVec2 imageWindowSize = ImVec2(frameSize.x * 0.5f, frameSize.y * 0.5f);
        ImVec2 controlsWindowPos = ImVec2(frameSize.x * 0.7f, frameSize.y * 0.1f);

        // Create a window to display the test image
        ImGui::SetNextWindowPos(imageWindowPos, ImGuiCond_Once);
        ImGui::SetNextWindowSize(imageWindowSize, ImGuiCond_Once);
        if(1)
        {
            ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar;
            ImGui::Begin("Image Window",&imgCtx->imgWindowOpen,window_flags);
            IMGUI_APP_MARKER("Image");
            if (ImGui::BeginMenuBar())
            {
                if (ImGui::BeginMenu("View"))
                {
                    IMGUI_APP_MARKER("Menu/View");
                    ImGui::MenuItem("CtrlPanel", "", &imgCtx->ctrlWindowOpen);
                    ImGui::MenuItem("HexPanel", "", &imgCtx->hexWindowOpen);
                    ImGui::EndMenu();
                }
                ImGui::EndMenuBar();
            }
            displaySize = ImGui::GetContentRegionAvail();
            ImGuiImage::Zoomable(textureId, displaySize, &zoomState);
#if 1
            ImRect rc = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
            ImVec2 mouseUVCoord = (io.MousePos - rc.Min) / rc.GetSize();
            mouseUVCoord.y = 1.f - mouseUVCoord.y;
            if (io.KeyShift && io.MouseDown[0] && mouseUVCoord.x >= 0.f && mouseUVCoord.y >= 0.f)
            {
                ImageInspect::inspect(width, height, dataPtr, mouseUVCoord, displaySize);
            }
#endif
            ImGui::End();
        }
        if (imgCtx->ctrlWindowOpen)
        {
            // Create a window displaying information about the test image
            ImGui::SetNextWindowPos(controlsWindowPos, ImGuiCond_Once);
            {
                ImGui::Begin("Controls Window");
                ImGui::Checkbox("Enable Zoom/Pan", &zoomState.zoomPanEnabled);
                ImGui::Checkbox("Maintain Aspect Ratio", &zoomState.maintainAspectRatio);
                if (ImGui::Button("Reset Zoom/Pan"))
                {
                    zoomState.zoomLevel = 1.0f;
                    zoomState.panOffset = ImVec2(0.0f, 0.0f);
                }
                ImGui::Separator();
                ImGui::Text("Texture Size: %zu x %zu", width, height);
                ImGui::Text("Display Size: %.0f x %.0f", displaySize.x, displaySize.y);
                ImGui::Text("Zoom Level: %.2f%%", zoomState.zoomLevel * 100.0f);
                ImGui::Text("Pan Offset: (%.2f, %.2f)", zoomState.panOffset.x * width,
                    zoomState.panOffset.y * height);
                ImGui::Text("Mouse Pos: (%.2f, %.2f)", zoomState.mousePosition.x,
                    zoomState.mousePosition.y);
                ImGui::Separator();
                ImGui::Text("Application average %.3f ms/frame (%.1f FPS)",
                    1000.0f / io.Framerate, io.Framerate);
                ImGui::End();
            }
        }
        if (imgCtx->hexWindowOpen)
        {
            static MemoryEditor mem_edit_1;
            static char data[0x10000];
            size_t data_size = 0x10000;
            mem_edit_1.DrawWindow("Memory Editor", data, data_size);
#if 0
            AppNotice notice;
            notice.Insert("this is a test");
            notice.Draw("Test",ImGuiToastType_Success,500);
#endif
        }
#if 0
        ImRect rc = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        ImVec2 mouseUVCoord = (io.MousePos - rc.Min) / rc.GetSize();
        mouseUVCoord.y = 1.f - mouseUVCoord.y;
        if (io.KeyShift && io.MouseDown[0] && mouseUVCoord.x >= 0.f && mouseUVCoord.y >= 0.f)
        {
            static const unsigned char data[0x10000] = {};
            ImageInspect::inspect(width, height, data, mouseUVCoord, displaySize);
        }
#endif
    }

    static AppContext appContext = {};
    void Initial()
    {
        static ImageContext imageCtx = {};
        appContext.ImageContext=&imageCtx;

        ImGuiIO* io = &ImGui::GetIO();

        // We must load a font before loading notify, because we cannot merge font-awesome with default font
        // FontDataOwnedByAtlas = false is required (also in ImGui::MergeIconsWithLatestFont())
        // because otherwise ImGui will call free() while freeing resources which will lead into a crash
        // since tahoma is defined as readonly and wasn't allocated with malloc()
        ImFontConfig font_cfg;
        font_cfg.FontDataOwnedByAtlas = false;
        io->Fonts->AddFontFromMemoryTTF((void*)tahoma, sizeof(tahoma), 17.f, &font_cfg);

        // Initialize notify
        ImGui::MergeIconsWithLatestFont(16.f, false);
    }

    APPStatus RenderUi()
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 imageWindowPos = ImVec2(frameSize.x * 0.1f, frameSize.y * 0.1f);
        ImVec2 imageWindowSize = ImVec2(frameSize.x * 0.5f, frameSize.y * 0.5f);
        ImVec2 controlsWindowPos = ImVec2(frameSize.x * 0.7f, frameSize.y * 0.1f);

        // Create a window to display the test image
        ImGui::SetNextWindowPos(imageWindowPos, ImGuiCond_Once);
        ImGui::SetNextWindowSize(imageWindowSize, ImGuiCond_Once);
        RenderWindowMenuBar(&appContext);
        if (appContext.ShowAppLog)
            RenderShowAppLog(&appContext);
        RenderImageWindow(&appContext);
        return appContext.AppStatus;
    }
    void CleanUp()
    {
        ImageContext* imgCtx=static_cast<ImageContext*>(appContext.ImageContext);
        if(imgCtx->textureId)
            glDeleteTextures(1, &imgCtx->textureId);

    }

}; //namespace 
#endif