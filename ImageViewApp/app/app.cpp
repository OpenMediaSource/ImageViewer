#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS
#endif

#define IMGUI_DEFINE_MATH_OPERATORS
#include "imgui.h"
#include "imgui_impl_opengl3_loader.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_glfw.h"
//opengl standard GL format defination (guarded for cross-platform compatibility)
#ifndef GL_RED
#define GL_RED	0x1903
#endif
#ifndef GL_RGB
#define GL_RGB	0x1907
#endif
#ifndef GL_BGR
#define GL_BGR	0x80E0
#endif
#ifndef GL_BGRA
#define GL_BGRA	0x80E1
#endif
#ifndef GL_R8
#define GL_R8	0x8229
#endif
#ifndef GL_LUMINANCE
#define GL_LUMINANCE 0x1909
#endif
#ifndef IMGUI_DISABLE
#include "imgui_internal.h"
// System includes
#include <ctype.h>          // toupper
#include <limits.h>         // INT_MIN, INT_MAX
#include <math.h>           // sqrtf, powf, cosf, sinf, floorf, ceilf
#include <stdio.h>          // vsnprintf, sscanf, printf
#include <fstream>          // ifstream (debug auto-load from open_files.txt)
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
#include "app.h"
#include "i18n.h"
#include "compare.h"

#include "image.h"
#include "imageformat.h"
#include "imageutils.h"
#include "log.h"
#include "imagedefines.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"
#include "zoomableImage/imgui_zoomable_image.h"
#include "memoryEditor/imgui_memory_editor.h"
#include "imgInspect/imgInspect.h"
#include "imGuiNotify/imgui_notify.h"
#include "imGuiNotify/tahoma.h"

#include <iostream>
#include <utility>
#include <memory>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <thread>
#include <atomic>
#include <mutex>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#endif
namespace Application
{
    ////////////////MIROCAL DEFINES//////////////////////////
#ifndef NDEBUG
#define IMGUI_LOG_START(X) do{\
        if(X==0)\
            ImGui::LogToFile(-1, "my_log.txt");\
        else\
            ImGui::LogToTTY(-1);\
    }while(0);

#define IMGUI_LOG_TEXT ImGui::LogText

#define IMGUI_LOG_FINISH do{\
        ImGui::LogFinish();\
    }while(0);
#else
#define IMGUI_LOG_START(X) do{}while(0);
#define IMGUI_LOG_TEXT(...) ((void)0)
#define IMGUI_LOG_FINISH do{}while(0);
#endif
#define DEFAULT_FONT_SIZE 14.0f
////////////////MIROCAL DEFINES//////////////////////////
    template <std::size_t N>
    int find_first_zero_bit(const std::bitset<N>& bits) {
        for (std::size_t i = 0; i < N; ++i) {
            if (!bits.test(i)) {    // test(i) returns true if bit i is set
                return static_cast<int>(i);
            }
        }
        return -1;   // all bits are set
    }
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
                ImGui::Checkbox(_T("Auto-scroll"), &AutoScroll);
                ImGui::EndPopup();
            }

            // Main window
            if (ImGui::Button(_T("Options")))
                ImGui::OpenPopup("Options");
            ImGui::SameLine();
            bool clear = ImGui::Button(_T("Clear"));
            ImGui::SameLine();
            bool copy = ImGui::Button(_T("Copy"));
            ImGui::SameLine();
            Filter.Draw(_T("Filter"), -100.0f);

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
    // Shared log buffer that captures slog() output for the in-app log UI.
    static AppLog g_AppLog;
    static std::mutex g_AppLogMutex;
    static void AppLogCallback(const char* msg) {
        std::lock_guard<std::mutex> lock(g_AppLogMutex);
        g_AppLog.AddLog("%s", msg);
    }
    // Result produced by background image loading thread.
    // No OpenGL calls — only CPU-side Mat construction.
    struct AsyncLoadResult {
        bool success;
        NsImage::Mat image;      // RGBA for OpenGL display
        NsImage::Mat oriImage;   // original format data
        int width;
        int height;
        int channels;
        int format;              // original pixel format (for GPU conversion)
        int errorCode;
        std::string errorMessage;

        // Raw pixel data (for GPU conversion on main thread)
        std::vector<unsigned char> rawData;
    };

    typedef struct _ImageContext
    {
        int imageID;
        std::string path;
        int width = 320;
        int height = 240;
        int channels = 4;
        int format = NsFormat::IMAGE_FORMAT_RGBA;
        unsigned long fileSize;
        ImGuiImage::State zoomState;
        GLuint textureId;
        GLuint demoTextureId;
        //read image ctrl flags
        bool hasImageLoaded = false;
        bool hasImageChecked = false;
        bool hasImageProbed = false;
        //image info value
        NsImage::Mat oriImage;//image original data read from file
        NsImage::Mat image;
        unsigned char* dataPtr;//image data pointer,point to mat.data()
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
        int last_selected_idx = 0;
        int cur_selected_idx = 0;
        //window output ui middle option
        int cur_out_idx = 0;
        int last_out_idx = 0;
        std::string outDir = ".";
        std::string outFile = ".\\output.bin";
        std::vector<int> supportedFormats;
    }ImageContext;

    typedef struct _BatchContext {
        typedef struct _BatchProStatus
        {
#define BATCH_PRO_STATUS_NONE 0xFF
#define BATCH_PRO_STATUS_FAILED -1
#define BATCH_PRO_STATUS_SUCCESS 0
            int proStatus = BATCH_PRO_STATUS_NONE;
            std::string inFile = "";
            std::string outFile = "";
        }BatchProStatus;
        // ---- Batch conversion state ----
        std::string batchInputDir = ".";
        std::string batchOutputDir = ".";

        std::vector<std::string> batchInFileList;
        std::vector<std::string> batchOutFileList;
        std::vector<BatchProStatus> batchProStatus;
        std::atomic<bool> batchRunning{ false };
        std::atomic<int> batchProgress{ 0 };  // 0-100
        std::atomic<int> batchCurrent{ 0 };
        std::atomic<int> batchTotal{ 0 };
        int batchSuccessCount = 0;
        int batchFailCount = 0;
        std::string batchLog;
        std::mutex batchLogMutex;
        std::thread batchThread;

        //YUV and RGB serial format property
        int batchInputWidth = 320;
        int batchInputHeight = 240;
        int batchInputFormat = NsFormat::IMAGE_FORMAT_RGB24; // NsFormat index, set at runtime
        int batchOutputWidth = 320;
        int batchOutputHeight = 240;
        int batchOutputFormat = NsFormat::IMAGE_FORMAT_RGB24; // NsFormat index, set at runtime

        //window ctrl ui middle value
        int last_in_idx = 0;
        int cur_in_idx = 0;
        //window output ui middle option
        int cur_out_idx = 0;
        int last_out_idx = 0;

        // supportedFormats == decodable (input); writableFormats == encodable
        // (output). The output dropdown must only list writableFormats.
        std::vector<int> supportedFormats;
        std::vector<int> writableFormats;
    }BatchContext;

    // Forward declaration (defined later in this file)
    static void AppNoticeMessage(const char* title, const char* content,
        ImGuiToastType type, int duration);

    // Global application context (accessible from all Application functions)
    static AppContext appContext = {};

    // ========================================================================
    // Cross-platform filesystem utility functions
    // (replaces std::filesystem for MinGW GCC 8.x compatibility)
    // ========================================================================

    static bool FileExists(const std::string& path)
    {
#ifdef _WIN32
        DWORD attrs = GetFileAttributesA(path.c_str());
        return (attrs != INVALID_FILE_ATTRIBUTES);
#else
        struct stat st;
        return (stat(path.c_str(), &st) == 0);
#endif
    }

    static bool IsDirectoryPath(const std::string& path)
    {
#ifdef _WIN32
        DWORD attrs = GetFileAttributesA(path.c_str());
        return (attrs != INVALID_FILE_ATTRIBUTES &&
            (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0);
#else
        struct stat st;
        return (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode));
#endif
    }
    // ========================================================================
    // Image file extension check
    // ========================================================================
    static bool IsImageFile(const std::string& path)
    {
        // Derived from the library's decodable *file* formats, so the open /
        // drag-drop filter stays in sync with actual codec support (and drops
        // extensions no decoder handles, e.g. .svg / .jp2). Raw pixel formats
        // (RGB/YUV/BAYER) are intentionally excluded.
        static const std::vector<std::string> extensions = [] {
            std::vector<std::string> exts;
            for (int f : NsFormat::queryReadableFormats()) {
                if (!NsFormat::isNormalFormat(f)) continue;
                for (const std::string& s : NsFormat::getSubfixFromFormat(f))
                    exts.push_back("." + s);
            }
            return exts;
        }();
        std::string lower = path;
        std::transform(lower.begin(), lower.end(), lower.begin(),
            [](unsigned char c) { return (char)std::tolower(c); });
        for (const auto& ext : extensions)
        {
            if (lower.size() >= ext.size() &&
                lower.compare(lower.size() - ext.size(), ext.size(), ext) == 0)
                return true;
        }
        return false;
    }

    // ========================================================================
    // Scan directory for image files (non-recursive, current directory only)
    // ========================================================================
    static std::vector<std::string> ScanDirectoryForImages(const std::string& dirPath)
    {
        std::vector<std::string> imageFiles;
#ifdef _WIN32
        std::string searchPath = dirPath + "\\*";
        WIN32_FIND_DATAA findData;
        HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);
        if (hFind != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                {
                    std::string fullPath = dirPath + "\\" + findData.cFileName;
                    if (IsImageFile(fullPath))
                        imageFiles.push_back(fullPath);
                }
            } while (FindNextFileA(hFind, &findData));
            FindClose(hFind);
        }
#else
        DIR* dir = opendir(dirPath.c_str());
        if (dir)
        {
            struct dirent* entry;
            while ((entry = readdir(dir)) != nullptr)
            {
                std::string fullPath = dirPath + "/" + entry->d_name;
                struct stat st;
                if (stat(fullPath.c_str(), &st) == 0 && S_ISREG(st.st_mode))
                {
                    if (IsImageFile(fullPath))
                        imageFiles.push_back(fullPath);
                }
            }
            closedir(dir);
        }
#endif
        return imageFiles;
    }
    static std::vector<std::string> ScanDirectoryFiltersForImages(const std::string& dirPath, const std::vector<std::string>& filters)
    {
        auto files = ScanDirectoryForImages(dirPath);
        if (filters.empty())
        {
            return files;
        }
        std::vector<std::string> filterFiles;
        for (const auto& item : files)
        {
            std::string ext = NsUtils::getFileExtension(item);
            for (const auto& subfix : filters)
            {
                if (ext == subfix)
                {
                    filterFiles.push_back(item);
                    break;
                }
            }
        }
        return filterFiles;
    }
    // ========================================================================
    // Recent files list — in-memory + recent_files.txt persistence
    // ========================================================================
    static void AddToRecentFiles(AppContext* APPCtx, const std::string& filePath)
    {
        // Deduplicate: remove existing entry if present
        auto it = std::find(APPCtx->recentFiles.begin(), APPCtx->recentFiles.end(), filePath);
        if (it != APPCtx->recentFiles.end())
            APPCtx->recentFiles.erase(it);

        // Insert at front of list
        APPCtx->recentFiles.insert(APPCtx->recentFiles.begin(), filePath);

        // Trim to max count
        while (APPCtx->recentFiles.size() > AppContext::MAX_RECENT_FILES)
            APPCtx->recentFiles.pop_back();
    }

    static void LoadRecentFiles(AppContext* APPCtx)
    {
        std::ifstream file("recent_files.txt");
        if (!file.is_open())
            return;
        std::string line;
        while (std::getline(file, line))
        {
            if (line.empty())
                continue;
            // Deduplicate: skip if the path already exists in the list
            if (std::find(APPCtx->recentFiles.begin(), APPCtx->recentFiles.end(), line)
                != APPCtx->recentFiles.end())
                continue;
            APPCtx->recentFiles.push_back(line);
        }
        // Trim to max count
        while (APPCtx->recentFiles.size() > AppContext::MAX_RECENT_FILES)
            APPCtx->recentFiles.pop_back();
    }

    static void SaveRecentFiles(const AppContext* APPCtx)
    {
        std::ofstream file("recent_files.txt", std::ios::trunc);
        if (!file.is_open())
            return;
        for (const auto& path : APPCtx->recentFiles)
            file << path << "\n";
    }

    // ========================================================================
    // Unified image file open entry (shared by dialog / drag-drop / recent files)
    // ========================================================================
    static void OpenImageFile(AppContext* APPCtx, const std::string& filePath)
    {
        // Check if the same file is already open (avoid duplicate windows)
        for (std::size_t i = 0; i < APPCtx->imageBits.size(); ++i)
        {
            if (APPCtx->imageBits.test(i))
            {
                ImageContext* existing = APPCtx->imageContext[i];
                if (existing && existing->path == filePath && existing->imgWindowOpen)
                {
                    char logBuf[256];
                    snprintf(logBuf, sizeof(logBuf),
                        _T("[info] file already open: %s\n"), filePath.c_str());
                    APPCtx->LogString.append(logBuf);
                    return;
                }
            }
        }

        // Find free slot
        int slot = find_first_zero_bit(APPCtx->imageBits);
        if (slot < 0)
        {
            AppNoticeMessage(_T("Error"), _T("Maximum image window count (256) reached."),
                ImGuiToastType_Error, 3000);
            return;
        }

        APPCtx->openPath = filePath;
        ImageContext* imgCtx = new ImageContext();
        imgCtx->path = filePath;
        imgCtx->imageID = slot;
        imgCtx->imgWindowOpen = true;

        // Cascade offset: each new window shifts down-right by 30px from the last
        int winOffsetPixel = 30;
        int cascadeOffset = (slot * winOffsetPixel) % (winOffsetPixel * MAX_IMAGE_WINDOW_COUNT);
        // Geometry must be derived from a valid viewport. Before the first
        // frame (e.g. a programmatic open) the main viewport is (0,0), which
        // would yield zero-sized windows that never expand. Fall back to the
        // IO display size and finally to a fixed default.
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        if (frameSize.x <= 0.0f || frameSize.y <= 0.0f)
            frameSize = ImGui::GetIO().DisplaySize;
        if (frameSize.x <= 0.0f || frameSize.y <= 0.0f)
            frameSize = ImVec2(1280.0f, 800.0f);
        imgCtx->initialPos = ImVec2(frameSize.x * 0.02f + cascadeOffset,
            frameSize.y * 0.08f + cascadeOffset);
        imgCtx->initialSize = ImVec2(frameSize.x * 0.5f, frameSize.y * 0.5f);
        int ret = NsImage::ImProbe(filePath, imgCtx->width, imgCtx->height,
            imgCtx->channels, imgCtx->format, imgCtx->fileSize);
        imgCtx->hasImageProbed = (ret == 0);
        APPCtx->imageBits.set(slot);
        APPCtx->imageContext[slot] = imgCtx;

        // Add to recent files list
        AddToRecentFiles(APPCtx, filePath);
    }

    // ========================================================================
    // Drag-and-drop file handling entry point
    // (called from Win32 WM_DROPFILES / GLFW drop callback)
    // ========================================================================
    void OpenImageFiles(const std::vector<std::string>& paths)
    {
        for (const auto& path : paths)
        {
            if (IsDirectoryPath(path))
            {
                auto images = ScanDirectoryForImages(path);
                for (const auto& img : images)
                    OpenImageFile(&appContext, img);
            }
            else if (FileExists(path))
            {
                OpenImageFile(&appContext, path);
            }
        }
    }

    void HandleDropFiles(const std::vector<std::string>& paths)
    {
        OpenImageFiles(paths);
    }
    static void AppNoticeMessage(const char* title, const char* content, ImGuiToastType type, int duration)
    {
        ImGui::SetNextWindowPos({ 50, 50 }, ImGuiCond_Once);
        ImGui::SetNextWindowSize({ 550, 550 }, ImGuiCond_Once);
        ImGuiToast toast(type, duration);
        toast.set_title(title);
        toast.set_content(content);
        ImGui::InsertNotification(toast);
        // Render toasts on top of everything, at the end of your code!
        // You should push style vars here
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 5.f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(43.f / 255.f, 43.f / 255.f, 43.f / 255.f, 100.f / 255.f));
        ImGui::RenderNotifications();
        ImGui::PopStyleVar(1); // Don't forget to Pop()
        ImGui::PopStyleColor(1);
    }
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
    static void RenderColorPicker(bool* isOpen)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 windowPos = ImVec2(frameSize.x * 0.5f, frameSize.y * 0.1f);
        ImVec2 windowSize = ImVec2(frameSize.x * 0.2f, frameSize.y * 0.2f);
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_Once);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        static ImVec4 color = ImVec4(114.0f / 255.0f, 144.0f / 255.0f, 154.0f / 255.0f, 255.0f / 255.0f);
        {
            char winBuf[64]; snprintf(winBuf, sizeof(winBuf), "%s##colorPicker", _T("ColorPicker"));
            ImGui::Begin(winBuf, isOpen);
        }
        IMGUI_APP_MARKER("Tools/ColorPicker");
        float w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.y) * 0.5f;
        ImGui::SetNextItemWidth(w);
        ImGui::ColorPicker3("##MyColor##1", (float*)&color,
            ImGuiColorEditFlags_PickerHueBar | ImGuiColorEditFlags_NoSidePreview |
            ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoAlpha);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(w);
        ImGui::ColorPicker3("##MyColor##2", (float*)&color,
            ImGuiColorEditFlags_PickerHueWheel | ImGuiColorEditFlags_NoSidePreview |
            ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoAlpha);
        ImGui::Spacing();
        ImGui::SetNextItemWidth(w * 1.8f);
        ImGui::ColorEdit4("HEX##0", (float*)&color,
            ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_InputRGB | ImGuiColorEditFlags_DisplayHex);
        ImGui::SetNextItemWidth(w * 1.8f);
        ImGui::DragFloat4("RGB##1", (float*)&color, 0.01f, 0.0f, 1.0f, "%.3f", ImGuiSliderFlags_ColorMarkers);
        static ImVec4 color_hsv(0.23f, 1.0f, 1.0f, 1.0f); // Stored as HSV!
        ImGui::ColorConvertRGBtoHSV(
            color.x, color.y, color.z,
            color_hsv.x, color_hsv.y, color_hsv.z
        );
        ImGui::SetNextItemWidth(w * 1.8f);
        ImGui::ColorEdit4("HSV##1", (float*)&color_hsv,
            ImGuiColorEditFlags_DisplayHSV | ImGuiColorEditFlags_InputHSV | ImGuiColorEditFlags_Float);
        ImGui::End();
    }
    // In-app log viewer — displays slog() output captured by g_AppLog.
    static void RenderShowAppLog()
    {
        ImGui::SetNextWindowSize(ImVec2(500, 400), ImGuiCond_FirstUseEver);
        { char winBuf[64]; snprintf(winBuf, sizeof(winBuf), "%s##debugLog", _T("Debug: Log")); ImGui::Begin(winBuf); }
        IMGUI_APP_MARKER("Debug/Log");
        ImGui::End();
        g_AppLog.Draw(_T("Debug: Log"));
    }

    static void RenderAboutWindow(bool* p_open)
    {
        {
            char winBuf[64]; snprintf(winBuf, sizeof(winBuf), "%s##about", _T("About Dear ImGui")); if (!ImGui::Begin(winBuf, p_open, ImGuiWindowFlags_AlwaysAutoResize))
            {
                ImGui::End();
                return;
            }
            IMGUI_APP_MARKER("Tools/About Dear ImGui");
            ImGui::Text("Dear ImGui %s (%d)", IMGUI_VERSION, IMGUI_VERSION_NUM);

            ImGui::TextLinkOpenURL("Homepage", "https://github.com/ocornut/imgui");
            ImGui::SameLine();
            ImGui::TextLinkOpenURL("FAQ", "https://github.com/ocornut/imgui/blob/master/docs/FAQ.md");
            ImGui::SameLine();
            ImGui::TextLinkOpenURL("Wiki", "https://github.com/ocornut/imgui/wiki");
            ImGui::SameLine();
            ImGui::TextLinkOpenURL("Extensions", "https://github.com/ocornut/imgui/wiki/Useful-Extensions");
            ImGui::SameLine();
            ImGui::TextLinkOpenURL("Releases", "https://github.com/ocornut/imgui/releases");
            ImGui::SameLine();
            ImGui::TextLinkOpenURL("Funding", "https://github.com/ocornut/imgui/wiki/Funding");

            ImGui::Separator();
            ImGui::Text("(c) 2014-2026 Omar Cornut");
            ImGui::Text("Developed by Omar Cornut and all Dear ImGui contributors.");
            ImGui::Text("Dear ImGui is licensed under the MIT License, see LICENSE for more information.");
            ImGui::Text("If your company uses this, please consider funding the project.");

            static bool show_config_info = false;
            ImGui::Checkbox(_T("Config/Build Information"), &show_config_info);
            if (show_config_info)
            {
                ImGuiIO& io = ImGui::GetIO();
                ImGuiStyle& style = ImGui::GetStyle();

                bool copy_to_clipboard = ImGui::Button(_T("Copy to clipboard"));
                ImVec2 child_size = ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * 18);
                ImGui::BeginChild(ImGui::GetID("cfg_infos"), child_size, ImGuiChildFlags_FrameStyle);
                if (copy_to_clipboard)
                {
                    ImGui::LogToClipboard();
                    ImGui::LogText("// (Copy from the next line. Keep the ``` markers for formatting.)\n");
                    ImGui::LogText("```cpp\n"); // Back quotes will make text appears without formatting when pasting on GitHub
                }

                ImGui::Text("Dear ImGui %s (%d)", IMGUI_VERSION, IMGUI_VERSION_NUM);
                ImGui::Separator();
                ImGui::Text("sizeof(size_t): %d, sizeof(ImDrawIdx): %d, sizeof(ImDrawVert): %d", (int)sizeof(size_t), (int)sizeof(ImDrawIdx), (int)sizeof(ImDrawVert));
                ImGui::Text("define: __cplusplus=%d", (int)__cplusplus);
#ifdef IMGUI_ENABLE_TEST_ENGINE
                ImGui::Text("define: IMGUI_ENABLE_TEST_ENGINE");
#endif
#ifdef IMGUI_DISABLE_OBSOLETE_FUNCTIONS
                ImGui::Text("define: IMGUI_DISABLE_OBSOLETE_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS
                ImGui::Text("define: IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS
                ImGui::Text("define: IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_WIN32_FUNCTIONS
                ImGui::Text("define: IMGUI_DISABLE_WIN32_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS
                ImGui::Text("define: IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_DEFAULT_FORMAT_FUNCTIONS
                ImGui::Text("define: IMGUI_DISABLE_DEFAULT_FORMAT_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_DEFAULT_MATH_FUNCTIONS
                ImGui::Text("define: IMGUI_DISABLE_DEFAULT_MATH_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_DEFAULT_FILE_FUNCTIONS
                ImGui::Text("define: IMGUI_DISABLE_DEFAULT_FILE_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_FILE_FUNCTIONS
                ImGui::Text("define: IMGUI_DISABLE_FILE_FUNCTIONS");
#endif
#ifdef IMGUI_DISABLE_DEFAULT_ALLOCATORS
                ImGui::Text("define: IMGUI_DISABLE_DEFAULT_ALLOCATORS");
#endif
#ifdef IMGUI_USE_BGRA_PACKED_COLOR
                ImGui::Text("define: IMGUI_USE_BGRA_PACKED_COLOR");
#endif
#ifdef _WIN32
                ImGui::Text("define: _WIN32");
#endif
#ifdef _WIN64
                ImGui::Text("define: _WIN64");
#endif
#ifdef __linux__
                ImGui::Text("define: __linux__");
#endif
#ifdef __APPLE__
                ImGui::Text("define: __APPLE__");
#endif
#ifdef _MSC_VER
                ImGui::Text("define: _MSC_VER=%d", _MSC_VER);
#endif
#ifdef _MSVC_LANG
                ImGui::Text("define: _MSVC_LANG=%d", (int)_MSVC_LANG);
#endif
#ifdef __MINGW32__
                ImGui::Text("define: __MINGW32__");
#endif
#ifdef __MINGW64__
                ImGui::Text("define: __MINGW64__");
#endif
#ifdef __GNUC__
                ImGui::Text("define: __GNUC__=%d", (int)__GNUC__);
#endif
#ifdef __clang_version__
                ImGui::Text("define: __clang_version__=%s", __clang_version__);
#endif
#ifdef __EMSCRIPTEN__
                ImGui::Text("define: __EMSCRIPTEN__");
#ifdef __EMSCRIPTEN_MAJOR__
                ImGui::Text("Emscripten: %d.%d.%d", __EMSCRIPTEN_MAJOR__, __EMSCRIPTEN_MINOR__, __EMSCRIPTEN_TINY__);
#else
                ImGui::Text("Emscripten: %d.%d.%d", __EMSCRIPTEN_major__, __EMSCRIPTEN_minor__, __EMSCRIPTEN_tiny__);
#endif
#endif
#ifdef IMGUI_HAS_VIEWPORT
                ImGui::Text("define: IMGUI_HAS_VIEWPORT");
#endif
#ifdef IMGUI_HAS_DOCK
                ImGui::Text("define: IMGUI_HAS_DOCK");
#endif
#ifdef NDEBUG
                ImGui::Text("define: NDEBUG");
#endif

                // Heuristic to detect no-op IM_ASSERT() macros
                // - This is designed so people opening bug reports would convey and notice that they have disabled asserts for Dear ImGui code.
                // - 16 is > strlen("((void)(_EXPR))") which we suggested in our imconfig.h template as a possible way to disable.
                int assert_runs_expression = 0;
                IM_ASSERT(++assert_runs_expression);
                int assert_expand_len = (int)strlen(IM_STRINGIFY((IM_ASSERT(true))));
                bool assert_maybe_disabled = (!assert_runs_expression || assert_expand_len <= 16);
                ImGui::Text("IM_ASSERT: runs expression: %s. expand size: %s%s",
                    assert_runs_expression ? "OK" : "KO", (assert_expand_len > 16) ? "OK" : "KO", assert_maybe_disabled ? " (MAYBE DISABLED?!)" : "");
                if (assert_maybe_disabled)
                {
                    ImGui::SameLine();
                    HelpMarker("IM_ASSERT() calls assert() by default. Compiling with NDEBUG will usually strip out assert() to nothing, which is NOT recommended because we use asserts to notify of programmer mistakes!");
                }

                ImGui::Separator();
                ImGui::Text("io.BackendPlatformName: %s", io.BackendPlatformName ? io.BackendPlatformName : "NULL");
                ImGui::Text("io.BackendRendererName: %s", io.BackendRendererName ? io.BackendRendererName : "NULL");
                ImGui::Text("io.ConfigFlags: 0x%08X", io.ConfigFlags);
                if (io.ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard)        ImGui::Text(" NavEnableKeyboard");
                if (io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad)         ImGui::Text(" NavEnableGamepad");
                if (io.ConfigFlags & ImGuiConfigFlags_NoMouse)                  ImGui::Text(" NoMouse");
                if (io.ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange)      ImGui::Text(" NoMouseCursorChange");
                if (io.ConfigFlags & ImGuiConfigFlags_NoKeyboard)               ImGui::Text(" NoKeyboard");
#ifdef IMGUI_HAS_DOCK
                if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable)            ImGui::Text(" DockingEnable");
                if (io.ConfigDockingNoSplit)                                    ImGui::Text("io.ConfigDockingNoSplit");
                if (io.ConfigDockingNoDockingOver)                              ImGui::Text("io.ConfigDockingNoDockingOver");
                if (io.ConfigDockingWithShift)                                  ImGui::Text("io.ConfigDockingWithShift");
                if (io.ConfigDockingAlwaysTabBar)                               ImGui::Text("io.ConfigDockingAlwaysTabBar");
                if (io.ConfigDockingTransparentPayload)                         ImGui::Text("io.ConfigDockingTransparentPayload");
#endif
                if (io.MouseDrawCursor)                                         ImGui::Text("io.MouseDrawCursor");
#ifdef IMGUI_HAS_VIEWPORT
                if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)          ImGui::Text(" ViewportsEnable");
                if (io.ConfigDpiScaleFonts)                                     ImGui::Text("io.ConfigDpiScaleFonts");
                if (io.ConfigDpiScaleViewports)                                 ImGui::Text("io.ConfigDpiScaleViewports");
                if (io.ConfigViewportsNoAutoMerge)                              ImGui::Text("io.ConfigViewportsNoAutoMerge");
                if (io.ConfigViewportsNoTaskBarIcon)                            ImGui::Text("io.ConfigViewportsNoTaskBarIcon");
                if (io.ConfigViewportsNoDecoration)                             ImGui::Text("io.ConfigViewportsNoDecoration");
                if (io.ConfigViewportsNoDefaultParent)                          ImGui::Text("io.ConfigViewportsNoDefaultParent");
#endif
                if (io.ConfigMacOSXBehaviors)                                   ImGui::Text("io.ConfigMacOSXBehaviors");
                if (io.ConfigNavMoveSetMousePos)                                ImGui::Text("io.ConfigNavMoveSetMousePos");
                if (io.ConfigNavCaptureKeyboard)                                ImGui::Text("io.ConfigNavCaptureKeyboard");
                if (io.ConfigInputTextCursorBlink)                              ImGui::Text("io.ConfigInputTextCursorBlink");
                if (io.ConfigWindowsResizeFromEdges)                            ImGui::Text("io.ConfigWindowsResizeFromEdges");
                if (io.ConfigWindowsMoveFromTitleBarOnly)                       ImGui::Text("io.ConfigWindowsMoveFromTitleBarOnly");
                if (io.ConfigMemoryCompactTimer >= 0.0f)                        ImGui::Text("io.ConfigMemoryCompactTimer = %.1f", io.ConfigMemoryCompactTimer);
                ImGui::Text("io.BackendFlags: 0x%08X", io.BackendFlags);
                if (io.BackendFlags & ImGuiBackendFlags_HasGamepad)             ImGui::Text(" HasGamepad");
                if (io.BackendFlags & ImGuiBackendFlags_HasMouseCursors)        ImGui::Text(" HasMouseCursors");
                if (io.BackendFlags & ImGuiBackendFlags_HasSetMousePos)         ImGui::Text(" HasSetMousePos");
#ifdef IMGUI_HAS_VIEWPORT
                if (io.BackendFlags & ImGuiBackendFlags_PlatformHasViewports)   ImGui::Text(" PlatformHasViewports");
                if (io.BackendFlags & ImGuiBackendFlags_HasMouseHoveredViewport)ImGui::Text(" HasMouseHoveredViewport");
                if (io.BackendFlags & ImGuiBackendFlags_HasParentViewport)      ImGui::Text(" HasParentViewport");
                if (io.BackendFlags & ImGuiBackendFlags_RendererHasViewports)   ImGui::Text(" RendererHasViewports");
#endif
                if (io.BackendFlags & ImGuiBackendFlags_RendererHasVtxOffset)   ImGui::Text(" RendererHasVtxOffset");
                if (io.BackendFlags & ImGuiBackendFlags_RendererHasTextures)    ImGui::Text(" RendererHasTextures");
                ImGui::Separator();
                ImGui::Text("io.Fonts: %d fonts, Flags: 0x%08X, TexSize: %d,%d", io.Fonts->Fonts.Size, io.Fonts->Flags, io.Fonts->TexData->Width, io.Fonts->TexData->Height);
                ImGui::Text("io.Fonts->FontLoaderName: %s", io.Fonts->FontLoaderName ? io.Fonts->FontLoaderName : "NULL");
                ImGui::Text("io.DisplaySize: %.2f,%.2f", io.DisplaySize.x, io.DisplaySize.y);
                ImGui::Text("io.DisplayFramebufferScale: %.2f,%.2f", io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
                ImGui::Separator();
                ImGui::Text("style.WindowPadding: %.2f,%.2f", style.WindowPadding.x, style.WindowPadding.y);
                ImGui::Text("style.WindowBorderSize: %.2f", style.WindowBorderSize);
                ImGui::Text("style.FramePadding: %.2f,%.2f", style.FramePadding.x, style.FramePadding.y);
                ImGui::Text("style.FrameRounding: %.2f", style.FrameRounding);
                ImGui::Text("style.FrameBorderSize: %.2f", style.FrameBorderSize);
                ImGui::Text("style.ItemSpacing: %.2f,%.2f", style.ItemSpacing.x, style.ItemSpacing.y);
                ImGui::Text("style.ItemInnerSpacing: %.2f,%.2f", style.ItemInnerSpacing.x, style.ItemInnerSpacing.y);

                if (copy_to_clipboard)
                {
                    ImGui::LogText("\n```\n");
                    ImGui::LogFinish();
                }
                ImGui::EndChild();
            }
            ImGui::End();
        }
    }

    static void RenderWindowMenuBar(AppContext* APPCtx)
    {
        if (ImGui::BeginMainMenuBar())
        {
            if (ImGui::BeginMenu(_T("File")))
            {
                IMGUI_APP_MARKER("Menu/File");
                //RenderWindowMenuBarFileOption(APPCtx);
                if (ImGui::MenuItem(_T("Open"), _T("Ctrl+O")))
                {
                    IGFD::FileDialogConfig config;
                    config.path = ".";
                    config.countSelectionMax = 0;
                    ImGuiFileDialog::Instance()->OpenDialog("ChooseFileDlgKey", _T("Choose Files"), ".*", config);
                }
                if (ImGui::MenuItem(_T("Save"), _T("Ctrl+S"))) {}
                if (ImGui::MenuItem(_T("Save As.."))) {}
                if (ImGui::BeginMenu(_T("Recent Files")))
                {
                    // --- Recent files list ---
                    if (!APPCtx->recentFiles.empty())
                    {
                        for (size_t i = 0; i < APPCtx->recentFiles.size(); i++)
                        {
                            std::string fileName = NsUtils::getFileName(APPCtx->recentFiles[i]);
                            std::string label = std::to_string(i + 1) + ". " + fileName;
                            // Check if file still exists on disk
                            bool exists = FileExists(APPCtx->recentFiles[i]);
                            if (ImGui::MenuItem(label.c_str(), nullptr, false, exists))
                            {
                                OpenImageFile(APPCtx, APPCtx->recentFiles[i]);
                            }
                            if (ImGui::BeginItemTooltip())
                            {
                                ImGui::TextUnformatted(APPCtx->recentFiles[i].c_str());
                                ImGui::EndTooltip();
                            }
                        }
                    }
                    ImGui::Separator();
                    if (ImGui::MenuItem(_T("Clear Recent Files")))
                    {
                        APPCtx->recentFiles.clear();
                    }
                    ImGui::EndMenu();
                }
                ImGui::Separator();
                if (ImGui::MenuItem(_T("Quit"), _T("Alt+F4"))) {
                    APPCtx->AppStatus = APPStatus::STATUS_QUIT;
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Settings")))
            {
                IMGUI_APP_MARKER("Menu/Settings");
                if (ImGui::BeginMenu(_T("Background")))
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
                if (ImGui::BeginMenu(_T("FontSize")))
                {
                    IMGUI_APP_MARKER("Memu/FontSize");
#define MAX_FONT_SIZE_CNT 12
                    int sz[MAX_FONT_SIZE_CNT] = { 10,11,12,13,14,15,16,17,18,19,20,21 };
                    float oldFontSize = APPCtx->ShowFontSize;
                    for (int i = 0; i < MAX_FONT_SIZE_CNT; i++)
                    {
                        bool isSelected = (int(APPCtx->ShowFontSize) == sz[i]);
                        char buffer[64];
                        sprintf(buffer, "%d", sz[i]);
                        ImGui::MenuItem(buffer, "", &isSelected);
                        if (isSelected)
                            APPCtx->ShowFontSize = 1.0 * sz[i];
                    }
                    float fontScale = APPCtx->ShowFontSize / oldFontSize;
                    if (fontScale != 1.0f)
                    {
                        float factor = APPCtx->ShowFontSize / DEFAULT_FONT_SIZE;
                        ImGuiIO& io = ImGui::GetIO();
                        io.FontGlobalScale = factor;
                        ImGuiStyle& style = ImGui::GetStyle();
                        style.ScaleAllSizes(factor);
                        char logstr[256] = { 0 };
                        sprintf(logstr, _T("[info] font size %.1f, show font size %.1f\n"), ImGui::GetFontSize(), APPCtx->ShowFontSize);
                        APPCtx->LogString.append(logstr);
                    }

                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(_T("Language")))
                {
                    bool isEn = (i18n::GetLanguage() == i18n::LANG_EN);
                    bool isZh = (i18n::GetLanguage() == i18n::LANG_ZH_CN);
                    if (ImGui::MenuItem(_T("English"), "", &isEn))   i18n::SetLanguage(i18n::LANG_EN);
                    if (ImGui::MenuItem(_T("Chinese"), "", &isZh))      i18n::SetLanguage(i18n::LANG_ZH_CN);
                    ImGui::EndMenu();
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Mode")))
            {
                IMGUI_APP_MARKER("Menu/Mode");
                bool isViewer = (APPCtx->currentMode == MODE_VIEWER);
                bool isConvert = (APPCtx->currentMode == MODE_CONVERT);
                bool isCompare = (APPCtx->currentMode == MODE_CONVERT);
                if (ImGui::MenuItem(_T("Viewer Mode"), "", &isViewer))
                    APPCtx->currentMode = MODE_VIEWER;
                if (ImGui::MenuItem(_T("Convert Mode"), "", &isConvert))
                    APPCtx->currentMode = MODE_CONVERT;
                if (ImGui::MenuItem(_T("Compare Mode"), "", &isCompare))
                    APPCtx->currentMode = MODE_COMPARE;
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Tools")))
            {
                IMGUI_APP_MARKER("Help");
                if (ImGui::BeginMenu(_T("DebugLog")))
                {
//                  ImGui::MenuItem(_T("Show Log"), "", &APPCtx->ShowAppLog);
                    ImGui::MenuItem(_T("Show FPS"), "", &APPCtx->ShowFps);
#ifndef NDEBUG
                    if (ImGui::MenuItem(_T("Log to File"), "", &APPCtx->EnableLogToFile)) {
                        set_log_output_mode(APPCtx->EnableLogToFile ? LOG_OUTPUT_FILE : LOG_OUTPUT_NONE);
                    }
#endif
                    ImGui::EndMenu();
                }
                //ImGui::MenuItem(_T("ColorPicker"), "", &APPCtx->ShowAppColorPicker);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Help")))
            {
                IMGUI_APP_MARKER("Help");
                ImGui::MenuItem(_T("About ImageViewer"), NULL, &APPCtx->ShowAbout);
                ImGui::EndMenu();
            }

            if (APPCtx->ShowFps)
            {
                ImGuiIO& io = ImGui::GetIO();
                char fpsText[64] = {};
                sprintf(fpsText, "FPS: %.1f (%.3f ms)", io.Framerate, 1000.0f / io.Framerate);
                float fpsTextWidth = ImGui::CalcTextSize(fpsText).x;
                ImGui::SameLine(ImGui::GetWindowWidth() - fpsTextWidth - ImGui::GetStyle().ItemSpacing.x);
                ImGui::TextUnformatted(fpsText);
            }

            ImGui::EndMainMenuBar();
        }
        // display
        ImVec2 dialogSize = ImGui::GetMainViewport()->Size * 0.65f;
        ImGui::SetNextWindowSize(dialogSize, ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("ChooseFileDlgKey")) {
            if (ImGuiFileDialog::Instance()->IsOk()) {
                auto selection = ImGuiFileDialog::Instance()->GetSelection();
                std::vector<std::string> paths;
                paths.reserve(selection.size());
                for (const auto& item : selection)
                    paths.push_back(item.second);
                OpenImageFiles(paths);
            }
            ImGuiFileDialog::Instance()->Close();
        }
    }
    // Short read/write capability marker appended to format combo labels.
    // ASCII on purpose so no new i18n entries are required:
    //   (RW) read+write, (R) read-only, (W) write-only.
    static const char* FormatCapabilitySuffix(int format)
    {
        bool readable = NsFormat::isFormatReadable(format);
        bool writable = NsFormat::isFormatWritable(format);
        if (readable && writable) return " (RW)";
        if (readable)             return " (R)";
        if (writable)             return " (W)";
        return "";
    }

    static void RenderImageSettingWindow(ImageContext* imgCtx)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        // Position setting panel to the right of the image window, using
        // the same cascade offset so they stay together.
        ImVec2 settingWindowPos = ImVec2(
            imgCtx->initialPos.x + imgCtx->initialSize.x + 10,
            imgCtx->initialPos.y);
        ImVec2 settingWindowSize = ImVec2(frameSize.x * 0.3f, frameSize.y * 0.2f);
        ImGui::SetNextWindowPos(settingWindowPos, ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(settingWindowSize, ImGuiCond_Appearing);

        char winTile[256] = {};
        {
            char display[128];
            sprintf(display, _T("Image ID %d Setting Window"), imgCtx->imageID);
            snprintf(winTile, sizeof(winTile), "%s##imgSettings", display);
        }
        if (ImGui::Begin(winTile))
        {
            IMGUI_APP_MARKER("Image/Settings");
            char w_str[128] = "";
            char w_hint[128] = "";
            char h_str[128] = "";
            char h_hint[128] = "";
            bool imgSizeChanged = false;
            sprintf(w_hint, "%d", imgCtx->width);
            sprintf(h_hint, "%d", imgCtx->height);
            ImGui::InputTextWithHint(_T("width"), w_hint, w_str, IM_COUNTOF(w_str), ImGuiInputTextFlags_EnterReturnsTrue);
            if (ImGui::IsItemDeactivatedAfterEdit() && strlen(w_str))
            {
                imgCtx->width = atoi(w_str);
                imgSizeChanged = true;
            }
            ImGui::SameLine(); HelpMarker(
                _T("image width here\n"));
            ImGui::InputTextWithHint(_T("height"), h_hint, h_str, IM_COUNTOF(h_str), ImGuiInputTextFlags_EnterReturnsTrue);
            if (ImGui::IsItemDeactivatedAfterEdit() && strlen(h_str))
            {
                imgCtx->height = atoi(h_str);
                imgSizeChanged = true;
            }
            ImGui::SameLine(); HelpMarker(
                _T("image height here\n"));
            static ImGuiComboFlags flags = 0;
            flags &= ~(ImGuiComboFlags_HeightMask_ & ~ImGuiComboFlags_HeightRegular);
            std::vector<int> items = NsFormat::queryReadableFormats();
            // Pass in the preview value visible before opening the combo (it could technically be different contents or not pulled from items[])
            std::string combo_preview_value = NsFormat::mapFormatToString(imgCtx->format)
                + FormatCapabilitySuffix(imgCtx->format);
            if (ImGui::BeginCombo(_T("format"), combo_preview_value.c_str(), flags))
            {
                for (int n = 0; n < items.size(); n++)
                {
                    const bool is_selected = (imgCtx->cur_selected_idx == n);
                    std::string str = NsFormat::mapFormatToString(items[n])
                        + FormatCapabilitySuffix(items[n]);
                    // const bool is_selected = (str.compare(combo_preview_value) == 0);
                    if (ImGui::Selectable(str.c_str(), is_selected))
                        imgCtx->cur_selected_idx = n;

                    // Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
                    if (is_selected)
                    {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                if (imgCtx->last_selected_idx != imgCtx->cur_selected_idx)
                {
                    imgSizeChanged = true;
                    imgCtx->format = items[imgCtx->cur_selected_idx];
                }
                imgCtx->last_selected_idx = imgCtx->cur_selected_idx;
                ImGui::EndCombo();
            }
            ImGui::SameLine(); HelpMarker(_T("image format here\n"));
            if (imgSizeChanged)
            {
                imgCtx->hasImageLoaded = false;
                imgCtx->image = NsImage::Mat(0, 0, 0);
                imgCtx->hasImageProbed = false;
            }
        }
        ImGui::End();
    }

    static void RenderFmtTransSettingWindow(ImageContext* imgCtx)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 imageWindowPos = ImVec2(frameSize.x * 0.7f, frameSize.y * 0.1f);
        ImVec2 imageWindowSize = ImVec2(frameSize.x * 0.5f, frameSize.y * 0.2f);
        // Create a window to display the test image
        ImGui::SetNextWindowPos(imageWindowPos, ImGuiCond_Once);
        ImGui::SetNextWindowSize(imageWindowSize, ImGuiCond_Once);
        int width = imgCtx->width, height = imgCtx->height;
        { char winBuf[64]; snprintf(winBuf, sizeof(winBuf), "%s##formatTrans", _T("Format Trans Window")); ImGui::Begin(winBuf); }
        IMGUI_APP_MARKER("Image/FormatTrans");
        char w_hint[128] = "";
        char h_hint[128] = "";
        sprintf(w_hint, "%d", width);
        sprintf(h_hint, "%d", height);
        ImGui::InputText(_T("width"), w_hint, IM_COUNTOF(w_hint), ImGuiInputTextFlags_ReadOnly);
        ImGui::SameLine(); HelpMarker(
            _T("image width here\n"));
        ImGui::InputText(_T("height"), h_hint, IM_COUNTOF(h_hint), ImGuiInputTextFlags_ReadOnly);
        ImGui::SameLine(); HelpMarker(
            _T("image height here\n"));
        static ImGuiComboFlags flags = 0;
        flags &= ~(ImGuiComboFlags_HeightMask_ & ~ImGuiComboFlags_HeightRegular);
        // Only writable formats may be selected as the conversion output.
        std::vector<int> items = NsFormat::queryWritableFormats();
        if (imgCtx->cur_out_idx < 0 || imgCtx->cur_out_idx >= (int)items.size())
            imgCtx->cur_out_idx = 0;
        int format = items[imgCtx->cur_out_idx];
        // Pass in the preview value visible before opening the combo (it could technically be different contents or not pulled from items[])
        std::string combo_preview_value = NsFormat::mapFormatToString(format)
            + FormatCapabilitySuffix(format);
        if (ImGui::BeginCombo(_T("format"), combo_preview_value.c_str(), flags))
        {
            for (int n = 0; n < (int)items.size(); n++)
            {
                const bool is_selected = (imgCtx->cur_out_idx == n);
                std::string str = NsFormat::mapFormatToString(items[n])
                    + FormatCapabilitySuffix(items[n]);
                if (ImGui::Selectable(str.c_str(), is_selected))
                    imgCtx->cur_out_idx = n;
                // Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
                if (is_selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        format = items[imgCtx->cur_out_idx];
        imgCtx->last_out_idx = imgCtx->cur_out_idx;
        ImGui::SameLine(); HelpMarker(_T("image format here\n"));
        std::string defaultOutdir = imgCtx->outDir;
        char output[256] = "";
        snprintf(output, sizeof(output), "%s", defaultOutdir.c_str());
        ImGui::InputText(_T("output"), output, IM_COUNTOF(output), ImGuiInputTextFlags_ElideLeft);
        //ImGui::InputTextWithHint("output", defaultOutdir.c_str(), output, IM_COUNTOF(output),ImGuiInputTextFlags_AutoSelectAll);
        if (ImGui::IsItemDeactivatedAfterEdit() && strlen(output))
        {
            imgCtx->outDir = output;
        }
        ImGui::SameLine();
        std::string fileName = NsUtils::getFileName(imgCtx->path);
        std::string subfix = NsFormat::mapFormatToString(format);
        auto defaultFilter = NsFormat::getSubfixFromFormat(format);
#ifdef _WIN32
        std::string defaultFile = imgCtx->outDir + "\\" + fileName + "." + subfix;
#else
        std::string defaultFile = imgCtx->outDir + "/" + fileName + "." + subfix;
#endif
        if (ImGui::Button(_T("Choose Dir")))
        {
            ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByTypeDir, "", ImVec4(0.5f, 1.0f, 0.9f, 0.9f));
            IGFD::FileDialogConfig config;
            config.path = defaultOutdir;
            config.fileName = defaultFile;
            ImGuiFileDialog::Instance()->OpenDialog("ChooseDirDlgKey", _T("Choose Directory"), subfix.c_str(), config);
        }
        ImGui::SameLine();
        HelpMarker(_T("image output location\n"));
        // display
        if (ImGuiFileDialog::Instance()->Display("ChooseDirDlgKey")) {
            if (ImGuiFileDialog::Instance()->IsOk()) { // action if OK
                std::string filePathName = ImGuiFileDialog::Instance()->GetFilePathName();
                std::string filePath = ImGuiFileDialog::Instance()->GetCurrentPath();
#ifdef _WIN32
                if (filePathName.empty())
                    imgCtx->outFile = filePath + "\\" + "." + subfix;
                else
                    imgCtx->outFile = filePath + "\\" + filePathName;
#else
                if (filePathName.empty())
                    imgCtx->outFile = filePath + "/" + "." + subfix;
                else
                    imgCtx->outFile = filePath + "/" + filePathName;
#endif
                // action
            }
            // close
            ImGuiFileDialog::Instance()->Close();
        }
        if (ImGui::Button(_T("Image Trans")))
        {
            int ret = -1;
            if (imgCtx->image.format() == format)
            {
                ret = NsImage::ImWrite(imgCtx->outDir, imgCtx->image, format);
                if (ret)
                {
                    IMGUI_LOG_TEXT("ImWrite Image (%dx%d) %s to %s \n", width, height, NsFormat::mapFormatToString(imgCtx->format).c_str(),
                        NsFormat::mapFormatToString(format).c_str());
                }
            }
            else if (imgCtx->oriImage.format() == format)
            {
                ret = NsImage::ImWrite(imgCtx->outDir, imgCtx->oriImage, format);
                if (ret)
                {
                    IMGUI_LOG_TEXT("ImWrite Image (%dx%d) %s to %s \n", width, height, NsFormat::mapFormatToString(imgCtx->format).c_str(),
                        NsFormat::mapFormatToString(format).c_str());
                }
            }
            else
            {
                NsImage::Mat image = imgCtx->image;
                if (!NsFormat::isNormalFormat(imgCtx->format))
                {
                    image = imgCtx->oriImage;
                }
                if (NsFormat::isNormalFormat(format))
                {
                    ret = NsImage::ImWrite(imgCtx->outFile, image, format);
                    if (ret)
                    {
                        IMGUI_LOG_TEXT("write %s failed\n", imgCtx->outFile.c_str());
                    }
                }
                else
                {
                    unsigned char* srcImage = image.data();
                    unsigned int dstSize = NsFormat::caculateImageSize(width, height, format);
                    unsigned char* dstImage = (unsigned char*)malloc(dstSize);
                    ret = NsImage::ImConvert(width, height, imgCtx->image.format(), srcImage, format, dstImage);
                    if (ret)
                    {
                        IMGUI_LOG_TEXT("Covert Image (%dx%d) %s to %s \n", width, height, NsFormat::mapFormatToString(imgCtx->format).c_str(),
                            NsFormat::mapFormatToString(format).c_str());
                    }
                    ret = NsImage::ImWrite(imgCtx->outFile, width, height, format, dstImage);
                    if (ret)
                    {
                        IMGUI_LOG_TEXT("write %s failed\n", imgCtx->outFile.c_str());
                    }
                    if (dstImage)free(dstImage);
                }
            }
        }
        ImGui::End();
    }
    // Forward declarations for GL functions called from PollAsyncLoads
    static void LoadUserImageToGL(ImageContext* imgCtx);
    static void LoadDefaultImageToGL(ImageContext* imgCtx);

    // ========================================================================
    // Cross-platform async loading
    // ========================================================================

    static AsyncLoadResult LoadImageDataAsync(
        std::string path, int width, int height,
        int format, bool hasProbed, unsigned long fileSize);

    static std::mutex g_ImageReadMutex;

    static NsImage::Mat ImReadThreadSafe(const std::string& path)
    {
        std::lock_guard<std::mutex> lock(g_ImageReadMutex);
        return NsImage::ImRead(path);
    }

    static NsImage::Mat ImReadThreadSafe(const std::string& path, int width, int height, int format)
    {
        std::lock_guard<std::mutex> lock(g_ImageReadMutex);
        return NsImage::ImRead(path, width, height, format);
    }

    inline void AsyncDoneReset(std::atomic<bool>& f) { f.store(false); }
    inline void AsyncDoneSignal(std::atomic<bool>& f) { f.store(true); }
    inline bool AsyncDoneIsReady(std::atomic<bool>& f) { return f.exchange(false); }
    inline void AsyncThreadReap(std::thread& t) { if (t.joinable()) t.join(); }

    // Parameter block for worker thread (heap-allocated, freed by thread proc)
    struct LoadThreadParams {
        ImageContext* imgCtx;
        std::string path;
        int width;
        int height;
        int format;
        bool hasProbed;
        unsigned long fileSize;
    };

    // Background thread procedure — CPU-only, no OpenGL, platform-independent
    static void LoadThreadProc(LoadThreadParams* p)
    {
        p->imgCtx->loadResult = LoadImageDataAsync(
            p->path, p->width, p->height,
            p->format, p->hasProbed, p->fileSize);

        AsyncDoneSignal(p->imgCtx->loadComplete);
        delete p;
    }

    // ========================================================================
    // Background-thread image loader — NO OpenGL calls, NO imgCtx mutation
    // ========================================================================
    static AsyncLoadResult LoadImageDataAsync(
        std::string path, int width, int height,
        int format, bool hasProbed, unsigned long fileSize)
    {
        AsyncLoadResult result;
        result.success = false;
        result.errorCode = IMAGE_ERROR_OK;

        // --- Phase 1: try loading using probed format info ---
        if (hasProbed)
        {
            NsImage::Mat mat(0, 0, 0);
            if (NsFormat::isNormalFormat(format))
            {
                mat = ImReadThreadSafe(path);
            }
            else if (format == NsFormat::IMAGE_FORMAT_RGBA ||
                format == NsFormat::IMAGE_FORMAT_RGB24)
            {
                mat = ImReadThreadSafe(path, width, height, format);
            }

            if (mat.cols() > 0 && mat.rows() > 0)
            {
                result.success = true;
                result.image = mat;
                result.oriImage = mat;
                result.width = mat.cols();
                result.height = mat.rows();
                result.channels = mat.channels();
                return result;
            }
        }

        // --- Phase 2: fallback raw read + convert ---
        unsigned int srcSize = NsFormat::caculateImageSize(width, height, format);

        if (fileSize != srcSize)
        {
            result.errorCode = IMAGE_ERROR_INVALID_SIZE;
            result.errorMessage = _T("File size mismatch with expected image dimensions");
            return result;
        }

        NsImage::Mat mat(0, 0, 0);
        if (format == NsFormat::IMAGE_FORMAT_RGBA ||
            format == NsFormat::IMAGE_FORMAT_RGB24)
        {
            mat = ImReadThreadSafe(path, width, height, format);
        }

        if (mat.cols() > 0 && mat.rows() > 0)
        {
            result.success = true;
            result.image = mat;
            result.oriImage = mat;
            result.width = mat.cols();
            result.height = mat.rows();
            result.channels = mat.channels();
            return result;
        }

        // Raw load as opaque format, then convert to RGBA
        unsigned char* srcImage = (unsigned char*)malloc(srcSize);
        if (!srcImage)
        {
            result.errorCode = IMAGE_ERROR_OUT_OF_MEMORY;
            result.errorMessage = _T("Out of memory");
            return result;
        }

        int ret = NsImage::ImRead(path, width, height, format, srcImage);
        if (ret != 0)
        {
            free(srcImage);
            result.errorCode = ret;
            result.errorMessage = ImageErrorToString(ret);
            return result;
        }

        // Deep copy oriImage into owned storage (Mat wrapping external data
        // would dangle after free(srcImage))
        {
            int ch = (int)NsImage::formatChannels(format);
            int depth = NsImage::formatDepth(format);
            NsImage::Mat oriCopy(width, height, ch, depth);
            std::memcpy(oriCopy.data(), srcImage, srcSize);
            result.oriImage = oriCopy;
        }

        // Store raw data for GPU conversion on main thread (requires OpenGL context)
        result.rawData.assign(srcImage, srcImage + srcSize);
        result.format = format;
        result.success = true;
        result.width = width;
        result.height = height;
        result.channels = 0; // Not yet converted

        free(srcImage);
        return result;
    }

    // ========================================================================
    // Entry point: dispatch async load if needed. Returns true if image is
    // already loaded and ready to display.
    // ========================================================================
    static bool LoadImageData(ImageContext* imgCtx)
    {
        // Already loaded — ready to display
        if (!imgCtx->image.empty())
        {
            return true;
        }

        // Nothing to load or already attempted and failed
        if (imgCtx->path.empty() || imgCtx->hasImageLoaded)
        {
            return false;
        }

        // Kick off async load if not already running
        if (!imgCtx->isLoading)
        {
            imgCtx->isLoading = true;
            AsyncDoneReset(imgCtx->loadComplete);

            // Build parameter block (freed by thread proc)
            LoadThreadParams* params = new LoadThreadParams();
            params->imgCtx = imgCtx;
            params->path = imgCtx->path;
            params->width = imgCtx->width;
            params->height = imgCtx->height;
            params->format = imgCtx->format;
            params->hasProbed = imgCtx->hasImageProbed;
            params->fileSize = imgCtx->fileSize;

            imgCtx->loadThread = std::thread(LoadThreadProc, params);
        }

        return false; // No data yet — caller shows default/loading
    }

    // ========================================================================
    // Per-frame poll: finalize completed async loads on the main thread.
    // Texture upload happens here because it requires an OpenGL context.
    // ========================================================================
    static void PollAsyncLoads(AppContext* appCtx)
    {
        for (std::size_t i = 0; i < appCtx->imageBits.size(); ++i)
        {
            if (!appCtx->imageBits.test(i))
                continue;

            ImageContext* imgCtx = appCtx->imageContext[i];
            if (!imgCtx || !imgCtx->isLoading)
                continue;

            // Check if the async load has finished (non-blocking)
            if (!AsyncDoneIsReady(imgCtx->loadComplete))
                continue;

            // Thread has finished — reap handle and take the result
            AsyncThreadReap(imgCtx->loadThread);

            auto result = imgCtx->loadResult;
            imgCtx->isLoading = false;

            if (result.success)
            {
                // Format conversion (ImConvert internally uses GPU for >1080p
                // when OpenGL context is available, CPU otherwise)
                if (!result.rawData.empty() && result.channels == 0)
                {
                    unsigned int dstSize = NsFormat::caculateImageSize(
                        result.width, result.height, NsFormat::IMAGE_FORMAT_RGBA);
                    std::vector<unsigned char> rgbaData(dstSize);

                    int ret = NsImage::ImConvert(result.width, result.height,
                        result.format, result.rawData.data(),
                        NsFormat::IMAGE_FORMAT_RGBA, rgbaData.data());
                    if (ret == 0)
                    {
                        NsImage::Mat rgbaMat(result.width, result.height, 4, NsImage::CV_8U);
                        std::memcpy(rgbaMat.data(), rgbaData.data(), dstSize);
                        result.image = rgbaMat;
                        result.channels = 4;
                    }
                    else
                    {
                        result.success = false;
                        result.errorCode = ret;
                        result.errorMessage = ImageErrorToString(ret);
                    }
                }

                imgCtx->image = result.image;
                imgCtx->oriImage = result.oriImage;
                imgCtx->width = result.width;
                imgCtx->height = result.height;
                imgCtx->channels = result.channels;
                imgCtx->hasImageLoaded = true;

                // Upload texture on main thread (OpenGL required)
                LoadUserImageToGL(imgCtx);
            }
            else
            {
                imgCtx->hasImageLoaded = true;
                char errBuf[512];
                snprintf(errBuf, sizeof(errBuf), _T("Load failed: %s"),
                    result.errorMessage.c_str());
                AppNoticeMessage(_T("Load Failed"), errBuf,
                    ImGuiToastType_Error, 500);
            }
        }
    }
    static void LoadDefaultImageToGL(ImageContext* imgCtx)
    {
        unsigned char* dataPtr = NULL;
        const size_t width = 320, height = 240;
        GLuint& textureId = imgCtx->demoTextureId;
        if (textureId == 0)
        {
            // Create an OpenGL texture
            // Initialize OpenGL texture
            glGenTextures(1, &textureId);
        }
        glBindTexture(GL_TEXTURE_2D, textureId);

        // Set texture parameters
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        static std::vector<uint8_t> data(width * height * 4);
        static bool hasFillData = false;
        if (hasFillData == false)
        {
            const size_t checkerSize = 20;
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
            hasFillData = true;
        }
        dataPtr = data.data();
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
        imgCtx->dataPtr = dataPtr;
    }

    static void LoadUserImageToGL(ImageContext* imgCtx)
    {
        unsigned char* dataPtr = NULL;
        const size_t width = imgCtx->width, height = imgCtx->height, channels = imgCtx->channels;
        // Only 1/3/4-channel layouts map to a GL upload.  Anything else (e.g.
        // a stray 2-channel buffer) would make glTexImage2D read more bytes
        // than the Mat owns, so skip the upload instead of over-reading.
        if (channels != 1 && channels != 3 && channels != 4)
        {
            return;
        }
        GLuint& textureId = imgCtx->textureId;
        if (textureId == 0)
        {
            // Create an OpenGL texture
            // Initialize OpenGL texture
            glGenTextures(1, &textureId);
        }
        glBindTexture(GL_TEXTURE_2D, textureId);
        // Set texture parameters
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        dataPtr = imgCtx->image.data();
        imgCtx->dataPtr = dataPtr;
        GLint format = GL_RGBA, interFormat = GL_RGBA;
        if (channels == 3)
        {
            interFormat = GL_RGB;
            format = GL_RGB;
        }
        else if (channels == 1)
        {
#if 0
            interFormat = GL_R8;
            format = GL_RED;
#else
            //convert gray color to RGBA format
            interFormat = GL_RGBA;
            format = GL_RGBA;
            size_t requiredSize = width * height * 4;
            if (imgCtx->grayPixelBuffer.size() != requiredSize)
            {
                imgCtx->grayPixelBuffer.resize(requiredSize);
                for (int i = 0;i < height;i++)
                    for (int j = 0;j < width;j++)
                    {
                        // Mat::at(row, col): i is the row, j is the column —
                        // passing them swapped tripped the at() bounds assert
                        // for every non-square 1-channel image (e.g. XBM).
                        unsigned char val = imgCtx->image.at<unsigned char>(i, j);
                        imgCtx->grayPixelBuffer[(i * width + j) * 4 + 0] = val;
                        imgCtx->grayPixelBuffer[(i * width + j) * 4 + 1] = val;
                        imgCtx->grayPixelBuffer[(i * width + j) * 4 + 2] = val;
                        imgCtx->grayPixelBuffer[(i * width + j) * 4 + 3] = 0xff;
                    }
            }
            dataPtr = imgCtx->grayPixelBuffer.data();
#endif
        }
        // Upload image data to texture
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            interFormat,
            static_cast<GLsizei>(width),
            static_cast<GLsizei>(height),
            0,
            format,
            GL_UNSIGNED_BYTE,
            dataPtr);

        // Unbind texture
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    static void RenderImageWindow(ImageContext* imgCtx)
    {
        GLuint textureId = 0;
        RenderImageSettingWindow(imgCtx);

        if (LoadImageData(imgCtx))
        {
            // Image already loaded (synchronous path for first frame after async completes)
            textureId = imgCtx->textureId;
        }
        else if (imgCtx->isLoading)
        {
            // Async load in progress — show default while waiting
            LoadDefaultImageToGL(imgCtx);
            textureId = imgCtx->demoTextureId;
        }
        else
        {
            // Load failed or no path — show default
            LoadDefaultImageToGL(imgCtx);
            textureId = imgCtx->demoTextureId;
        }

        unsigned char* dataPtr = imgCtx->dataPtr;
        const size_t width = imgCtx->width, height = imgCtx->height, channels = imgCtx->channels;
        // Our state
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        ImGuiImage::State& zoomState = imgCtx->zoomState;
        zoomState.textureSize = ImVec2(width, height);

        ImVec4 clearColor{ 0.45f, 0.55f, 0.60f, 1.00f };
        ImVec2 displaySize{ 0, 0 };
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2& imageWindowPos = imgCtx->initialPos;
        ImVec2& imageWindowSize = imgCtx->initialSize;
        // ---- Window flags (maximized = no decorations) ----
        ImGuiWindowFlags window_flags = 0;
        if (!imgCtx->isMaximized)
            window_flags |= ImGuiWindowFlags_MenuBar;
        if (imgCtx->isMaximized)
            window_flags |= ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoMove;

        // ---- Window position / size (maximized = fill viewport) ----
        if (imgCtx->isMaximized)
        {
            ImGuiViewport* vp = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(vp->Pos);
            ImGui::SetNextWindowSize(vp->Size);
        }
        else if (imgCtx->needsRestore)
        {
            // Force-restore saved position/size after un-maximize.
            // ImGuiCond_Always is required because ImGuiCond_Once would
            // be ignored (the window already has a stored position from
            // the maximized state).
            ImGui::SetNextWindowPos(imgCtx->savedPos, ImGuiCond_Always);
            ImGui::SetNextWindowSize(imgCtx->savedSize, ImGuiCond_Always);
            imgCtx->needsRestore = false;
        }
        else
        {
            ImGui::SetNextWindowPos(imageWindowPos, ImGuiCond_Once);
            ImGui::SetNextWindowSize(imageWindowSize, ImGuiCond_Once);
        }

        char winTitle[256] = {};
        {
            char display[128];
            sprintf(display, _T("Image ID %d :%s%s"),
                imgCtx->imageID,
                imgCtx->path.c_str(),
                imgCtx->isLoading ? _T(" [Loading...]") : "");
            snprintf(winTitle, sizeof(winTitle), "%s##imgViewer%d", display, imgCtx->imageID);
        }
        if (ImGui::Begin(winTitle, &imgCtx->imgWindowOpen, window_flags))
        {
            IMGUI_APP_MARKER("Image");

            // ---- F11 / Ctrl+F: toggle maximize / restore ----
            bool toggleMax = false;
            if (ImGui::IsKeyPressed(ImGuiKey_F11))
                toggleMax = true;
            if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F))
                toggleMax = true;

            if (toggleMax)
            {
                if (imgCtx->isMaximized)
                {
                    imgCtx->isMaximized = false;
                    imgCtx->needsRestore = true;
                }
                else
                {
                    imgCtx->savedPos = ImGui::GetWindowPos();
                    imgCtx->savedSize = ImGui::GetWindowSize();
                    imgCtx->isMaximized = true;
                }
            }

            // ---- Menu bar (hidden when maximized) ----
            if (!imgCtx->isMaximized && ImGui::BeginMenuBar())
            {
                if (ImGui::BeginMenu(_T("View")))
                {
                    IMGUI_APP_MARKER("Menu/View");
                    ImGui::MenuItem(_T("CtrlPanel"), "", &imgCtx->ctrlWindowOpen);
                    ImGui::MenuItem(_T("HexPanel"), "", &imgCtx->hexWindowOpen);
                    ImGui::Separator();
                    if (ImGui::MenuItem(_T("Maximize (F11/Ctrl+F)"), _T("F11"), &imgCtx->isMaximized))
                    {
                        if (imgCtx->isMaximized)
                        {
                            imgCtx->savedPos = ImGui::GetWindowPos();
                            imgCtx->savedSize = ImGui::GetWindowSize();
                        }
                        else
                        {
                            imgCtx->needsRestore = true;
                        }
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(_T("Operation")))
                {
                    IMGUI_APP_MARKER("Menu/Operation");
                    ImGui::MenuItem(_T("Format Trans"), "", &imgCtx->formatTransOpen);
                    ImGui::EndMenu();
                }
                ImGui::EndMenuBar();
            }

            // --- Loading indicator ---
            if (imgCtx->isLoading)
            {
                ImVec2 avail = ImGui::GetContentRegionAvail();
                ImGui::SetCursorPos(ImVec2(
                    avail.x * 0.5f - 100.0f,
                    avail.y * 0.3f));
                ImGui::BeginGroup();
                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                    _T("Loading image..."));
                // Spinner animation using frame counter
                static const char spinner[] = { '|', '/', '-', '\\' };
                int frameIdx = (ImGui::GetFrameCount() / 10) % 4;
                ImGui::SameLine();
                ImGui::Text("%c", spinner[frameIdx]);

                ImGui::Spacing();
                ImGui::TextWrapped(_T("File: %s"), imgCtx->path.c_str());
                ImGui::EndGroup();
            }
            else
            {
                displaySize = ImGui::GetContentRegionAvail();
                ImGuiImage::Zoomable(textureId, displaySize, &zoomState);
                ImRect rc = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
                ImVec2 mouseUVCoord = (io.MousePos - rc.Min) / rc.GetSize();
                mouseUVCoord.y = 1.f - mouseUVCoord.y;
                if (io.KeyShift && io.MouseDown[0] && mouseUVCoord.x >= 0.f && mouseUVCoord.y >= 0.f)
                {
                    ImageInspect::inspect(width, height, channels, dataPtr, mouseUVCoord, displaySize);
                }
            }
        }
        ImGui::End();
        if (imgCtx->ctrlWindowOpen)
        {
            ImVec2 frameSize = ImGui::GetMainViewport()->Size;
            // Position controls panel to the right of the image window, using
            // the same cascade offset so they stay together.
            ImVec2 controlsWindowPos = ImVec2(
                imgCtx->initialPos.x,
                imgCtx->initialPos.y + imgCtx->initialSize.y + 30);
            ImVec2 controlsWindowSize = ImVec2(frameSize.x * 0.3f, frameSize.y * 0.4f);
            ImGui::SetNextWindowPos(controlsWindowPos, ImGuiCond_Appearing);
            ImGui::SetNextWindowSize(controlsWindowSize, ImGuiCond_Appearing);
            {
                char windowTile[256] = {};
                {
                    char display[128];
                    sprintf(display, _T("ImageID %d Controls"), imgCtx->imageID);
                    snprintf(windowTile, sizeof(windowTile), "%s##imgCtrls", display);
                }
                ImGui::Begin(windowTile);
                ImGui::Checkbox(_T("Enable Zoom/Pan"), &zoomState.zoomPanEnabled);
                ImGui::Checkbox(_T("Maintain Aspect Ratio"), &zoomState.maintainAspectRatio);
                if (ImGui::Button(_T("Reset Zoom/Pan")))
                {
                    zoomState.zoomLevel = 1.0f;
                    zoomState.panOffset = ImVec2(0.0f, 0.0f);
                }
                ImGui::Separator();
                ImGui::Text(_T("Texture Size: %zu x %zu"), width, height);
                ImGui::Text(_T("Display Size: %.0f x %.0f"), displaySize.x, displaySize.y);
                ImGui::Text(_T("Zoom Level: %.2f%%"), zoomState.zoomLevel * 100.0f);
                ImGui::Text(_T("Pan Offset: (%.2f, %.2f)"), zoomState.panOffset.x * width,
                    zoomState.panOffset.y * height);
                ImGui::Text(_T("Mouse Pos: (%.2f, %.2f)"), zoomState.mousePosition.x,
                    zoomState.mousePosition.y);
                ImGui::End();
            }
        }
        if (imgCtx->hexWindowOpen)
        {
            static MemoryEditor memEditor;
            size_t dataSize = width * height * channels;
            char windowTile[256] = {};
            {
                char display[128];
                sprintf(display, _T("ImageID %d Memory Editor"), imgCtx->imageID);
                snprintf(windowTile, sizeof(windowTile), "%s##imgMemEd", display);
            }
            memEditor.DrawWindow(windowTile, dataPtr, dataSize);
        }
        if (imgCtx->formatTransOpen) {
            RenderFmtTransSettingWindow(imgCtx);
        }

    }

    // ========================================================================
    // Batch Conversion Mode — thread procedure
    // ========================================================================
    static void BatchConvertThreadProc(BatchContext* batchCtx)
    {
        int outFormat = batchCtx->batchOutputFormat;
        int inFormat = batchCtx->batchInputFormat;
        std::string outDir = batchCtx->batchOutputDir;
        for (size_t i = 0; i < batchCtx->batchProStatus.size(); i++)
        {
            if (!batchCtx->batchRunning.load())
                break; // cancelled
            BatchContext::BatchProStatus& status = batchCtx->batchProStatus[i];
            const std::string inPath = status.inFile;
            const std::string outPath = status.outFile;
            int& result = status.proStatus;
            // Read the source image
            NsImage::Mat img;
            if (NsFormat::isNormalFormat(inFormat))
            {
                img = NsImage::ImRead(inPath);
            }
            else if (NsFormat::isYUVFormat(inFormat) ||
                NsFormat::isRGBFormat(inFormat) ||
                NsFormat::isRAWFormat(inFormat))
            {
                img = NsImage::ImRead(inPath, batchCtx->batchInputWidth, batchCtx->batchInputHeight, inFormat);
            }
            if (img.cols() <= 0 || img.rows() <= 0)
            {
                // Try with probed format — but only raw pixel formats have a
                // fixed raw size; re-reading file formats (PNG/JPEG/XBM/HDR/
                // SVG, ...) through the raw overload is meaningless and the
                // raw ImRead rejects them with an error.
                int w = 0, h = 0, ch = 0, fmt = 0;
                unsigned long fsize = 0;
                if (NsImage::ImProbe(inPath, w, h, ch, fmt, fsize) == 0 &&
                    !NsFormat::isNormalFormat(fmt))
                    img = NsImage::ImRead(inPath, w, h, fmt);
            }
            if (img.cols() > 0 && img.rows() > 0)
            {
                int ret = -1;
                if (NsFormat::isNormalFormat(outFormat))
                {
                    unsigned char* srcImage = img.data();
                    int height = img.rows();
                    int width = img.cols();
                    int srcFormat = img.format();
                    int dstSize = NsFormat::caculateImageSize(width, height, NsFormat::IMAGE_FORMAT_RGBA);
                    std::vector<unsigned char> dstBuf(dstSize);
                    unsigned char* dstImage = dstBuf.data();
                    ret = NsImage::ImConvert(width, height, srcFormat, srcImage, NsFormat::IMAGE_FORMAT_RGBA, dstImage);
                    if (ret == 0)
                    {
                        NsImage::Mat img(width, height, NsFormat::IMAGE_FORMAT_RGBA, dstImage);
                        ret = NsImage::ImWrite(outPath.c_str(), img, outFormat);
                    }
                }
                else if (NsFormat::isYUVFormat(outFormat) ||
                    NsFormat::isRGBFormat(outFormat) ||
                    NsFormat::isRAWFormat(outFormat))
                {
                    unsigned char* srcImage = img.data();
                    int height = img.rows();
                    int width = img.cols();
                    int srcFormat = img.format();
                    int dstSize = NsFormat::caculateImageSize(width, height, outFormat);
                    std::vector<unsigned char> dstBuf(dstSize);
                    unsigned char* dstImage = dstBuf.data();
                    ret = NsImage::ImConvert(width, height, srcFormat, srcImage, outFormat, dstImage);
                    if (ret == 0)
                    {
                        NsImage::Mat img(width, height, outFormat, dstImage);
                        ret = NsImage::ImWrite(outPath.c_str(), img, outFormat);
                    }
                }
                if (ret == 0)
                {
                    result = BATCH_PRO_STATUS_SUCCESS;
                    batchCtx->batchSuccessCount++;
                }
                else
                {
                    result = BATCH_PRO_STATUS_FAILED;
                    batchCtx->batchFailCount++;
                }
            }
            else
            {
                result = BATCH_PRO_STATUS_FAILED;
                batchCtx->batchFailCount++;
            }
        }
        batchCtx->batchRunning = false;
    }
    // ========================================================================
    // Batch Conversion UI
    // ========================================================================
    static void RenderBatchConvertWindow(BatchContext* batchCtx)
    {
        // Output dropdown lists only writable formats; input stays readable.
        std::vector<int> fmtItems = batchCtx->writableFormats;
        bool running = batchCtx->batchRunning.load();
        ImVec2 viewportSize = ImGui::GetMainViewport()->Size;
        float menuBarHeight = ImGui::GetFrameHeight();
        ImGui::SetNextWindowPos(ImVec2(0, menuBarHeight), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(viewportSize.x, viewportSize.y - menuBarHeight), ImGuiCond_Always);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoMove
            | ImGuiWindowFlags_NoCollapse
            | ImGuiWindowFlags_NoSavedSettings;
        char winBuf[64];
        snprintf(winBuf, sizeof(winBuf), "%s##batchConvert", _T("Batch Image Convert"));
        if (!ImGui::Begin(winBuf, nullptr, flags))
        {
            ImGui::End();
            return;
        }

#define RENDER_INPUT_UI(batchInputDir) do{ \
                    ImGui::TextUnformatted(_T("Input Directory"));\
                    ImGui::SameLine();\
                    char inputDirBuf[512] = {};\
                    strncpy(inputDirBuf, batchInputDir.c_str(), sizeof(inputDirBuf) - 1);\
                    ImGui::PushItemWidth(400);\
                    if (ImGui::InputText("##inputDir", inputDirBuf, sizeof(inputDirBuf),\
                                        ImGuiInputTextFlags_EnterReturnsTrue))\
                        batchInputDir = inputDirBuf;\
                    ImGui::PopItemWidth();\
                    ImGui::SameLine();\
                    if (ImGui::Button(_T("Browse##input")))\
                    {\
                        IGFD::FileDialogConfig config;\
                        config.path = batchInputDir.empty() ? "." : batchInputDir;\
                        ImGuiFileDialog::Instance()->OpenDialog("BatchInputDirDlgKey",\
                                                                _T("Choose Directory"), nullptr, config);\
                    }\
            }while(0);
        //////////////////////////////////////////////////////////////
        // ---- Format Settings (tab-based) ----
        ImGui::SeparatorText(_T("Src Settings"));
        {
            if (ImGui::BeginTabBar("##formatTabs"))
            {
                // JPEG
                if (ImGui::BeginTabItem(_T("JPEG")))
                {
                    batchCtx->batchInputFormat = NsFormat::IMAGE_FORMAT_JPEG;
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of jpeg "));
                    ImGui::EndTabItem();
                }
                // PNG
                if (ImGui::BeginTabItem(_T("PNG")))
                {
                    batchCtx->batchInputFormat = NsFormat::IMAGE_FORMAT_PNG;
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of png "));
                    ImGui::EndTabItem();
                }
                // TIFF
                if (ImGui::BeginTabItem(_T("TIFF")))
                {
                    batchCtx->batchInputFormat = NsFormat::IMAGE_FORMAT_TIFF;
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of tiff "));
                    ImGui::EndTabItem();
                }
                // WebP
                if (ImGui::BeginTabItem(_T("WebP")))
                {
                    batchCtx->batchInputFormat = NsFormat::IMAGE_FORMAT_WEBP;
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of webp "));
                    ImGui::EndTabItem();
                }
                // YUV
                if (ImGui::BeginTabItem(_T("YUV/RGB")))
                {
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                    ImGui::SameLine();
                    char w_str[128] = "";
                    char w_hint[128] = "";
                    char h_str[128] = "";
                    char h_hint[128] = "";
                    sprintf(w_hint, "%d", batchCtx->batchInputWidth);
                    sprintf(h_hint, "%d", batchCtx->batchInputHeight);
                    ImGui::PushItemWidth(100);
                    ImGui::InputTextWithHint(_T("width"), w_hint, w_str, IM_COUNTOF(w_str), ImGuiInputTextFlags_EnterReturnsTrue);
                    if (ImGui::IsItemDeactivatedAfterEdit() && strlen(w_str))
                    {
                        batchCtx->batchInputWidth = atoi(w_str);
                    }
                    ImGui::PopItemWidth();
                    ImGui::SameLine();
                    ImGui::PushItemWidth(100);
                    ImGui::InputTextWithHint(_T("height"), h_hint, h_str, IM_COUNTOF(h_str), ImGuiInputTextFlags_EnterReturnsTrue);
                    if (ImGui::IsItemDeactivatedAfterEdit() && strlen(h_str))
                    {
                        batchCtx->batchInputHeight = atoi(h_str);
                    }
                    ImGui::PopItemWidth();
                    ImGui::SameLine();
                    ImGuiComboFlags flags = 0;
                    flags &= ~(ImGuiComboFlags_HeightMask_ & ~ImGuiComboFlags_HeightRegular);
                    std::vector<int> items = batchCtx->supportedFormats;
                    // Pass in the preview value visible before opening the combo (it could technically be different contents or not pulled from items[])
                    std::string combo_preview_value = NsFormat::mapFormatToString(items[batchCtx->last_in_idx])
                        + FormatCapabilitySuffix(items[batchCtx->last_in_idx]);
                    ImGui::PushItemWidth(100);
                    if (ImGui::BeginCombo(_T("format"), combo_preview_value.c_str(), flags))
                    {
                        for (int n = 0; n < items.size(); n++)
                        {
                            const bool is_selected = (batchCtx->cur_in_idx == n);
                            std::string str = NsFormat::mapFormatToString(items[n])
                                + FormatCapabilitySuffix(items[n]);
                            // const bool is_selected = (str.compare(combo_preview_value) == 0);
                            if (ImGui::Selectable(str.c_str(), is_selected))
                                batchCtx->cur_in_idx = n;
                            // Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
                            if (is_selected)
                            {
                                ImGui::SetItemDefaultFocus();
                            }
                        }
                        if (batchCtx->last_in_idx != batchCtx->cur_in_idx)
                        {
                            batchCtx->batchInputFormat = items[batchCtx->cur_in_idx];
                        }
                        batchCtx->last_in_idx = batchCtx->cur_in_idx;
                        ImGui::EndCombo();
                    }
                    ImGui::PopItemWidth();
                    ImGui::SameLine(); HelpMarker(
                        _T("image width/height/format here\n"));
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        // ----Open Input File dialog handling ----
        if (ImGuiFileDialog::Instance()->Display("BatchInputDirDlgKey"))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
                batchCtx->batchInputDir = ImGuiFileDialog::Instance()->GetCurrentPath();
            ImGuiFileDialog::Instance()->Close();
        }
        batchCtx->batchOutputWidth = batchCtx->batchInputWidth;
        batchCtx->batchOutputHeight = batchCtx->batchInputHeight;
        //////////////////////////////////////////////////////////////
        // ---- Output section ----
        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, batchCtx->batchOutputDir.c_str(), sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(400);
        if (ImGui::InputText("##outputDir", outputDirBuf, sizeof(outputDirBuf),
            ImGuiInputTextFlags_EnterReturnsTrue))
            batchCtx->batchOutputDir = outputDirBuf;
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##output")))
        {
            IGFD::FileDialogConfig config;
            config.path = batchCtx->batchOutputDir.empty() ? "." : batchCtx->batchOutputDir;
            ImGuiFileDialog::Instance()->OpenDialog("BatchOutputDirDlgKey",
                _T("Choose Directory"), nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->Display("BatchOutputDirDlgKey"))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
                batchCtx->batchOutputDir = ImGuiFileDialog::Instance()->GetCurrentPath();
            ImGuiFileDialog::Instance()->Close();
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Output Format"));
        ImGui::SameLine();
        std::string previewOutFmt = NsFormat::mapFormatToString(fmtItems[batchCtx->last_out_idx])
            + FormatCapabilitySuffix(fmtItems[batchCtx->last_out_idx]);
        ImGui::PushItemWidth(200);
        ImGuiComboFlags comboFlags = 0;
        if (ImGui::BeginCombo("##outFormat", previewOutFmt.c_str(), comboFlags))
        {
            for (int n = 0; n < (int)fmtItems.size(); n++)
            {
                bool sel = (batchCtx->cur_out_idx == n);
                std::string s = NsFormat::mapFormatToString(fmtItems[n])
                    + FormatCapabilitySuffix(fmtItems[n]);
                if (ImGui::Selectable(s.c_str(), sel))
                    batchCtx->cur_out_idx = n;
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        if (batchCtx->last_out_idx != batchCtx->cur_out_idx)
        {
            batchCtx->batchOutputFormat = fmtItems[batchCtx->cur_out_idx];
        }
        batchCtx->last_out_idx = batchCtx->cur_out_idx;
        ImGui::PopItemWidth();
        // ---- Scan files ----
        ImGui::SeparatorText(_T("Dir Operation"));
        if (ImGui::Button(_T("Scan Files"), ImVec2(200, 0)))
        {
            if (!batchCtx->batchInputDir.empty())
            {
                std::vector<std::string> subfixVec = NsFormat::getSubfixFromFormat(batchCtx->batchInputFormat);
                auto files = ScanDirectoryFiltersForImages(batchCtx->batchInputDir, subfixVec);
                batchCtx->batchInFileList = files;
                if (!batchCtx->batchOutputDir.empty())
                {
                    for (auto item : files)
                    {
                        std::string fileName = NsUtils::getFileName(item);
                        auto subfix = NsFormat::mapFormatToString(batchCtx->batchOutputFormat);
#ifdef _WIN32
                        std::string dstfile = batchCtx->batchOutputDir + "\\" + fileName + "." + subfix;
#else
                        std::string dstfile = batchCtx->batchOutputDir + "/" + fileName + "." + subfix;
#endif
                        // Skip if already in the output list
                        if (std::find(batchCtx->batchOutFileList.begin(),
                            batchCtx->batchOutFileList.end(), dstfile)
                            != batchCtx->batchOutFileList.end())
                            continue;
                        batchCtx->batchOutFileList.push_back(dstfile);
                        BatchContext::BatchProStatus status;
                        status.inFile = item;
                        status.outFile = dstfile;
                        batchCtx->batchProStatus.push_back(status);
                    }
                }
            }
        }
        if (running)
            ImGui::BeginDisabled();
        ImGui::SameLine();
        if (ImGui::Button(_T("Start Convert"), ImVec2(200, 0)))
        {
            if (!batchCtx->batchProStatus.empty())
            {
                batchCtx->batchRunning = true;
                batchCtx->batchThread = std::thread(BatchConvertThreadProc, batchCtx);
            }
        }
        if (running)
            ImGui::EndDisabled();
        // ---- Conversion controls ----
        if (running)
        {
            ImGui::SameLine();
            if (ImGui::Button(_T("Cancel"), ImVec2(200, 0)))
            {
                batchCtx->batchRunning = false;
                // Join previous batch thread if it finished (safety for re-click)
                if (batchCtx->batchThread.joinable())
                    batchCtx->batchThread.join();
            }
        }
        ImGui::SeparatorText(_T("Transfer Result"));
        // When using ScrollX or ScrollY we need to specify a size for our table container!
        // Otherwise by default the table will fit all available space, like a BeginChild() call.
        if (!batchCtx->batchProStatus.empty())
        {
            float textBaseHeight = ImGui::GetTextLineHeight();
            ImVec2 outer_size = ImVec2(0.0f, textBaseHeight * 8);
            static ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersV | ImGuiTableFlags_Resizable |
                ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable;
            int fileCnt = batchCtx->batchProStatus.size();
            if (ImGui::BeginTable("process_table", 3, flags, outer_size))
            {
                ImGui::TableSetupScrollFreeze(0, 1); // Make top row always visible
                ImGui::TableSetupColumn("Src", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Dst", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Result", ImGuiTableColumnFlags_None);
                ImGui::TableHeadersRow();
                // Use clipper for large vertical lists
                ImGuiListClipper clipper;
                clipper.Begin(fileCnt);
                while (clipper.Step())
                {
                    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++)
                    {
                        ImGui::TableNextRow();
                        for (int column = 0; column < 3; column++)
                        {
                            ImGui::TableSetColumnIndex(column);
                            switch (column)
                            {
                            case 0:
                                ImGui::Text("%s", batchCtx->batchProStatus[row].inFile.c_str());
                                break;
                            case 1:
                                ImGui::Text("%s", batchCtx->batchProStatus[row].outFile.c_str());
                                break;
                            case 2:
                                ImGui::Text("%d", batchCtx->batchProStatus[row].proStatus);
                                break;
                            default:break;
                            }
                        }
                    }
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

#ifndef NDEBUG
    // (one file path per line; lines starting with '#' are skipped)
    // ========================================================================
    static void LoadFilesFromFileList()
    {
        std::ifstream file("open_files.txt");
        if (!file.is_open())
            return; // no file list — proceed normally

        appContext.LogString += "[debug] loading open_files.txt\n";
        std::vector<std::string> paths;
        std::string line;
        while (std::getline(file, line))
        {
            // Trim trailing whitespace/carriage return
            while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r'))
                line.pop_back();
            // Skip empty lines and comments
            if (line.empty() || line[0] == '#')
                continue;
            paths.push_back(line);
        }
        if (!paths.empty())
            OpenImageFiles(paths);
    }
#endif

    void Initial()
    {
        // Initialize translation system (detect system language)
        i18n::Init();

        ImGuiIO* io = &ImGui::GetIO();
        // We must load a font before loading notify, because we cannot merge font-awesome with default font
        // FontDataOwnedByAtlas = false is required (also in ImGui::MergeIconsWithLatestFont())
        // because otherwise ImGui will call free() while freeing resources which will lead into a crash
        // since tahoma is defined as readonly and wasn't allocated with malloc()
        ImFontConfig font_cfg;
        font_cfg.FontDataOwnedByAtlas = false;
        io->Fonts->AddFontFromMemoryTTF((void*)tahoma, sizeof(tahoma), DEFAULT_FONT_SIZE, &font_cfg);

        // Merge CJK font for Chinese UI (try system fonts first)
        {
            ImFontConfig cjk_cfg;
            cjk_cfg.MergeMode = true;
            cjk_cfg.FontDataOwnedByAtlas = false;
            // Build glyph ranges for CJK (Simplified Chinese)
            static const ImWchar cjk_ranges[] = {
                0x0020, 0x00FF,   // Basic Latin + Latin Supplement
                0x2000, 0x206F,   // General Punctuation
                0x3000, 0x30FF,   // CJK Symbols and Punctuation, Hiragana, Katakana
                0x4E00, 0x9FFF,   // CJK Unified Ideographs (common)
                0xFF00, 0xFFEF,   // Halfwidth and Fullwidth Forms
                0,
            };
            bool cjkLoaded = false;
#ifdef _WIN32
            const char* cjkFontPaths[] = {
                "C:\\Windows\\Fonts\\msyh.ttc",
                "C:\\Windows\\Fonts\\simhei.ttf",
                "C:\\Windows\\Fonts\\simsun.ttc",
                nullptr
            };
            for (int i = 0; cjkFontPaths[i] && !cjkLoaded; ++i) {
                FILE* f = fopen(cjkFontPaths[i], "rb");
                if (f) { fclose(f); cjkLoaded = true; }
                if (cjkLoaded)
                    io->Fonts->AddFontFromFileTTF(cjkFontPaths[i], DEFAULT_FONT_SIZE, &cjk_cfg, cjk_ranges);
            }
#else
            const char* cjkFontPaths[] = {
                "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
                "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
                "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
                nullptr
            };
            for (int i = 0; cjkFontPaths[i] && !cjkLoaded; ++i) {
                FILE* f = fopen(cjkFontPaths[i], "rb");
                if (f) { fclose(f); cjkLoaded = true; }
                if (cjkLoaded)
                    io->Fonts->AddFontFromFileTTF(cjkFontPaths[i], DEFAULT_FONT_SIZE, &cjk_cfg, cjk_ranges);
            }
#endif
            if (!cjkLoaded) {
                appContext.LogString += "[warn] CJK font not found; Chinese text may display as boxes\n";
            }
        }

        // Initialize notify
        ImGui::MergeIconsWithLatestFont(16.f, false);
        //reservered log buffer space
        appContext.LogString.reserve(8192);
        appContext.ShowFontSize = DEFAULT_FONT_SIZE;
        LoadRecentFiles(&appContext);
        appContext.imageBits.reset();
        memset(appContext.imageContext, 0, sizeof(appContext.imageContext));
        appContext.supportedFormats.reserve(256);
        appContext.supportedFormats = NsFormat::queryReadableFormats();
        appContext.writableFormats = NsFormat::queryWritableFormats();
        // NOTE: debug batch open (open_files.txt) is deferred to the first
        // rendered frame — see RenderUi(). Opening here would size windows
        // from a not-yet-initialized (0,0) main viewport.
        // Route slog() output into the in-app log UI.
        set_log_output_mode(LOG_OUTPUT_NONE);
        set_log_callback(AppLogCallback);
        if (!appContext.LogString.empty()) {
            g_AppLog.AddLog("%s", appContext.LogString.c_str());
            appContext.LogString.clear();
        }
    }

    APPStatus RenderUi()
    {
#ifndef NDEBUG
        // ImGui's logging (LogToFile/LogBegin) requires a current window,
        // which only exists inside a frame. Initial() runs before the first
        // ImGui::NewFrame(), so starting the debug session log there would
        // dereference a NULL CurrentWindow. Start it once, here instead.
        static bool sLogStarted = false;
        if (!sLogStarted) { IMGUI_LOG_START(0); sLogStarted = true; }

        // open_files.txt batch open must run inside a frame: OpenImageFile
        // derives window geometry from the main viewport, which is (0,0)
        // before the first ImGui::NewFrame() and would yield zero-sized
        // windows that never expand.
        static bool sOpenedFileList = false;
        if (!sOpenedFileList) { sOpenedFileList = true; LoadFilesFromFileList(); }
#endif
        // Finalize any completed async image loads before rendering
        PollAsyncLoads(&appContext);

        RenderWindowMenuBar(&appContext);
        if (appContext.ShowAbout) { RenderAboutWindow(&appContext.ShowAbout); }
        if (appContext.ShowAppLog) { RenderShowAppLog(); }
        if (appContext.ShowAppColorPicker) { RenderColorPicker(&appContext.ShowAppColorPicker); }

        if (appContext.currentMode == MODE_CONVERT)
        {
            // ---- Batch Convert Mode ----
            if (!appContext.batchContext)
            {
                appContext.batchContext = new BatchContext();
                appContext.batchContext->supportedFormats = appContext.supportedFormats;
                appContext.batchContext->writableFormats = appContext.writableFormats;
                {
                    int inIdx = NsFormat::getFormatIndexIn(appContext.batchContext->supportedFormats,
                                                           appContext.batchContext->batchInputFormat);
                    if (inIdx < 0) {
                        inIdx = 0;
                        if (!appContext.batchContext->supportedFormats.empty())
                            appContext.batchContext->batchInputFormat =
                                appContext.batchContext->supportedFormats[0];
                    }
                    appContext.batchContext->last_in_idx = inIdx;
                    appContext.batchContext->cur_in_idx = inIdx;

                    int outIdx = NsFormat::getFormatIndexIn(appContext.batchContext->writableFormats,
                                                            appContext.batchContext->batchOutputFormat);
                    if (outIdx < 0) {
                        outIdx = 0;
                        if (!appContext.batchContext->writableFormats.empty())
                            appContext.batchContext->batchOutputFormat =
                                appContext.batchContext->writableFormats[0];
                    }
                    appContext.batchContext->last_out_idx = outIdx;
                    appContext.batchContext->cur_out_idx = outIdx;
                }
            }
            RenderBatchConvertWindow(appContext.batchContext);
        }
        else if(appContext.currentMode == MODE_COMPARE)
        {
            //OpenCompareWindow(APPCtx);
            //RenderCompareWindow(&appContext);
        }
        else
        {
            // ---- Viewer Mode (existing behavior) ----
            for (std::size_t i = 0; i < appContext.imageBits.size(); ++i) {
                if (appContext.imageBits.test(i)) {
                    ImageContext* imgCtx = appContext.imageContext[i];
                    if (imgCtx->imgWindowOpen)
                    {
                        imgCtx->supportedFormats = appContext.supportedFormats;
                        RenderImageWindow(imgCtx);
                    }
                    else {
                        // Async load still in progress — wait for completion
                        if (imgCtx->isLoading) {
                            AsyncThreadReap(imgCtx->loadThread);
                            imgCtx->isLoading = false;
                        }
                        if (imgCtx->textureId)
                            glDeleteTextures(1, &imgCtx->textureId);
                        if (imgCtx->demoTextureId)
                            glDeleteTextures(1, &imgCtx->demoTextureId);
                        appContext.imageContext[i] = NULL;
                        appContext.imageBits.set(i, false);
                        delete imgCtx;
                    }
                }
            }
        }
        return appContext.AppStatus;
    }
    void CleanUp()
    {
        // Persist recent files list
        SaveRecentFiles(&appContext);

        // Stop the compare worker first — it holds its own Mat snapshots
        // (shared pixel data), so joining before the image windows are
        // reaped below is safe either way.
        //CloseCompareWindow(&appContext);

        // Wait for any pending async image loads before destroying contexts
        for (std::size_t i = 0; i < appContext.imageBits.size(); ++i) {
            if (appContext.imageBits.test(i)) {
                ImageContext* imgCtx = appContext.imageContext[i];
                if (imgCtx && imgCtx->isLoading) {
                    AsyncThreadReap(imgCtx->loadThread);
                    imgCtx->isLoading = false;
                }
            }
        }

        for (std::size_t i = 0; i < appContext.imageBits.size(); ++i) {
            if (appContext.imageBits.test(i)) {
                ImageContext* imgCtx = appContext.imageContext[i];
                if (imgCtx->textureId)
                    glDeleteTextures(1, &imgCtx->textureId);
                if (imgCtx->demoTextureId)
                    glDeleteTextures(1, &imgCtx->demoTextureId);
                appContext.imageContext[i] = NULL;
                appContext.imageBits.set(i, false);
                delete imgCtx;
            }
        }
        if (appContext.batchContext)
        {
            // Cancel any running batch conversion
            BatchContext* batchCtx = (BatchContext*)appContext.batchContext;
            batchCtx->batchRunning = false;
            if (batchCtx->batchThread.joinable())
                batchCtx->batchThread.join();
            delete batchCtx;
        }
        IMGUI_LOG_FINISH;
    }
}; //namespace
#endif