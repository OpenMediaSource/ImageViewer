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
#include <fstream>          // ifstream (debug auto-load from openFiles.txt)
#include <stdlib.h>         // NULL, malloc, free, atoi
#include <stdint.h>         // intptr_t
#if !defined(_MSC_VER) || _MSC_VER >= 1800
#include <inttypes.h>       // PRId64/PRIu64, not avail in some MinGW headers.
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
#include "format_scope.h"
#include "file_dialog_utils.h"
#include "batch_convert.h"
#include "batch_scale.h"
#include "batch_post.h"
#include "batch_rename.h"
#include "i18n.h"
#include "app_links.h"
#include "version.h"
#include "platform_paths.h"
#include "compare.h"
#include "superres.h"
#include "restore.h"
#include "batch_watermark.h"
#include "sdr2hdr.h"
#include "hdr2sdr.h"
#include "imageplugin_client.h"
#include "imageplugin/types.h"
#include "split.h"
#include "image_gl.h"
#include "image_loader.h"

#include "image.h"
#include "imageformat.h"
#include "imageutils.h"
#include "job_utils.h"
#include "plugin_license.h"
#include "log.h"
#include "perfstat.h"
#include "imagedefines.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"
#include "zoomableImage/imgui_zoomable_image.h"
#include "memoryEditor/imgui_memory_editor.h"
#include "imgInspect/imgInspect.h"
#include "imGuiNotify/imgui_notify.h"
#include "imGuiNotify/tahoma.h"

#include <iostream>
#include <map>
#include <set>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <utility>
#include <memory>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <ctime>
#include <string.h>         // strcmp/strlen (perf window)
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#endif
namespace Application
{
    ////////////////MIROCAL DEFINES//////////////////////////
#define DEFAULT_FONT_SIZE 14.0f
////////////////MIROCAL DEFINES//////////////////////////
    template <std::size_t N>
    int findFirstZeroBit(const std::bitset<N>& bits) {
        for (std::size_t i = 0; i < N; ++i) {
            if (!bits.test(i)) {    // test(i) returns true if bit i is set
                return static_cast<int>(i);
            }
        }
        return -1;   // all bits are set
    }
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

    bool IsDirectoryPath(const std::string& path)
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

    static std::string GetDirectoryFromFilePath(const std::string& filePath)
    {
        const size_t pos = filePath.find_last_of("/\\");
        if (pos == std::string::npos)
            return ".";
        if (pos == 0)
            return filePath.substr(0, 1);
#ifdef _WIN32
        if (pos == 2 && filePath.size() > 1 && filePath[1] == ':')
            return filePath.substr(0, 3);
#endif
        return filePath.substr(0, pos);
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
            for (int f : Format::QueryReadableFormats()) {
                if (!Format::IsNormalFormat(f)) continue;
                for (const std::string& s : Format::GetExtensionsFromFormat(f))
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
    std::vector<std::string> ScanDirectoryForImages(const std::string& dirPath)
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

    static std::string NormalizeExtension(const std::string& extension)
    {
        std::string normalized = extension;
        if (!normalized.empty() && normalized.front() == '.')
            normalized.erase(normalized.begin());
        std::transform(normalized.begin(), normalized.end(), normalized.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return normalized;
    }

    // ========================================================================
    // Scan directory for files matching a set of extensions. Unlike
    // ScanDirectoryForImages this does not filter through IsImageFile, so it
    // can also list raw pixel formats (YUV/RGB) used by the batch modes.
    // ========================================================================
    std::vector<std::string> ScanDirectoryByExtensions(
        const std::string& dirPath, const std::vector<std::string>& extensions)
    {
        std::vector<std::string> matchedFiles;
        std::vector<std::string> filters;
        filters.reserve(extensions.size());
        for (const auto& extension : extensions)
        {
            const std::string normalized = NormalizeExtension(extension);
            if (!normalized.empty())
                filters.push_back(normalized);
        }

        auto matchesFilters = [&filters](const std::string& filePath) {
            if (filters.empty())
                return true;
            const std::string extension = ImageUtils::GetFileExtension(filePath);
            return std::find(filters.begin(), filters.end(), extension)
                != filters.end();
        };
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
                    if (matchesFilters(fullPath))
                        matchedFiles.push_back(fullPath);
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
                if (stat(fullPath.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
                    matchesFilters(fullPath))
                {
                    matchedFiles.push_back(fullPath);
                }
            }
            closedir(dir);
        }
#endif
        return matchedFiles;
    }

    // ========================================================================
    // Recent files list — in-memory; persisted via appConfig.txt (recent= keys)
    // ========================================================================
    static void AddToRecentFiles(AppContext* appCtx, const std::string& filePath)
    {
        // Deduplicate: remove existing entry if present
        auto it = std::find(appCtx->recentFiles.begin(), appCtx->recentFiles.end(), filePath);
        if (it != appCtx->recentFiles.end())
            appCtx->recentFiles.erase(it);

        // Insert at front of list
        appCtx->recentFiles.insert(appCtx->recentFiles.begin(), filePath);

        // Trim to max count
        while (appCtx->recentFiles.size() > AppContext::kMaxRecentFiles)
            appCtx->recentFiles.pop_back();
    }

    // ========================================================================
    // UI theme + recent files — combined appConfig.txt persistence
    //   theme=dark|light|classic
    //   recent=<path>   (repeated; order = list order, most recent first)
    // Legacy recentFiles.txt (plain path lines) is still read on load and
    // removed after a successful save, so migration happens on first exit.
    // ========================================================================
    static void ApplyTheme(AppTheme theme)
    {
        switch (theme)
        {
        case THEME_LIGHT:   ImGui::StyleColorsLight();   break;
        case THEME_CLASSIC: ImGui::StyleColorsClassic(); break;
        case THEME_DARK:
        default:            ImGui::StyleColorsDark();    break;
        }
    }

    static AppTheme ParseTheme(const std::string& value)
    {
        if (value == "light")   return THEME_LIGHT;
        if (value == "classic") return THEME_CLASSIC;
        return THEME_DARK;
    }

    static const char* ThemeName(AppTheme theme)
    {
        switch (theme)
        {
        case THEME_LIGHT:   return "light";
        case THEME_CLASSIC: return "classic";
        case THEME_DARK:
        default:            return "dark";
        }
    }

    // Append one recent-file entry: skip empties/duplicates, cap at max count
    static void AddRecentFileEntry(AppContext* appCtx, const std::string& path)
    {
        if (path.empty())
            return;
        if (std::find(appCtx->recentFiles.begin(), appCtx->recentFiles.end(), path)
            != appCtx->recentFiles.end())
            return;
        appCtx->recentFiles.push_back(path);
        while (appCtx->recentFiles.size() > AppContext::kMaxRecentFiles)
            appCtx->recentFiles.pop_back();
    }

    // key=value config, unknown keys/values ignored (fall back to defaults)
    static void LoadConfig(AppContext* appCtx)
    {
        // Settings live in a writable, CWD-independent location so a build
        // launched from Finder/Explorer keeps its theme and recent files.
        const std::string configPath = Platform::ConfigPath("appConfig.txt");
        std::ifstream file(configPath);
        if (file.is_open())
        {
            std::string line;
            while (std::getline(file, line))
            {
                size_t eq = line.find('=');
                if (eq == std::string::npos)
                    continue;
                std::string key = line.substr(0, eq);
                std::string value = line.substr(eq + 1);
                if (key == "theme")
                    appCtx->theme = ParseTheme(value);
                else if (key == "recent")
                    AddRecentFileEntry(appCtx, value);
            }
        }

        // Legacy migration: recentFiles.txt (plain path lines) may hold entries
        // not yet present in appConfig.txt — merge them in on the first run
        // after upgrading. Entries loaded above keep their position (the new
        // file wins on duplicates).
        const std::string legacyPath = Platform::ConfigPath("recentFiles.txt");
        std::ifstream legacy(legacyPath);
        if (legacy.is_open())
        {
            std::string line;
            while (std::getline(legacy, line))
                AddRecentFileEntry(appCtx, line);
        }
    }

    static void SaveConfig(const AppContext* appCtx)
    {
        {
            const std::string configPath = Platform::ConfigPath("appConfig.txt");
            std::ofstream file(configPath, std::ios::trunc);
            if (!file.is_open())
                return;
            file << "theme=" << ThemeName(appCtx->theme) << "\n";
            for (const auto& path : appCtx->recentFiles)
                file << "recent=" << path << "\n";
        }
        // Remove the legacy file only after the combined save succeeded;
        // if we crashed before this point the old list is still on disk.
        std::remove(Platform::ConfigPath("recentFiles.txt").c_str());
    }

    AppTheme GetTheme()
    {
        return appContext.theme;
    }

    // ========================================================================
    // Unified image file open entry (shared by dialog / drag-drop / recent files)
    // ========================================================================
    static std::vector<ImageContext*> g_manualSettingsPrompts;

    static void QueueManualSettingsPrompt(ImageContext* imgCtx)
    {
        if (std::find(g_manualSettingsPrompts.begin(),
            g_manualSettingsPrompts.end(), imgCtx) == g_manualSettingsPrompts.end())
        {
            g_manualSettingsPrompts.push_back(imgCtx);
        }
    }

    static void RemoveManualSettingsPrompt(ImageContext* imgCtx)
    {
        g_manualSettingsPrompts.erase(
            std::remove(g_manualSettingsPrompts.begin(),
                g_manualSettingsPrompts.end(), imgCtx),
            g_manualSettingsPrompts.end());
    }

    // Must be called while an image window is current: OpenPopup/BeginPopupModal
    // use the current window's ID stack.
    static void RenderManualSettingsPrompt()
    {
        while (!g_manualSettingsPrompts.empty() &&
            !g_manualSettingsPrompts.front()->imgWindowOpen)
        {
            g_manualSettingsPrompts.erase(g_manualSettingsPrompts.begin());
        }
        if (g_manualSettingsPrompts.empty())
            return;

        ImageContext* imgCtx = g_manualSettingsPrompts.front();
        const char* popupId = "Image settings required##manualImageSettings";
        if (!ImGui::IsPopupOpen(popupId))
            ImGui::OpenPopup(popupId);

        if (ImGui::BeginPopupModal(popupId, NULL,
            ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextWrapped("%s",
                _T("The image format could not be detected. Set the width, height and format in the image window's menu bar, then the image will load automatically."));
            ImGui::Spacing();
            ImGui::TextDisabled("%s", imgCtx->path.c_str());
            ImGui::Spacing();
            if (ImGui::Button(_T("OK"), ImVec2(120.0f, 0.0f)))
            {
                ImGui::CloseCurrentPopup();
                g_manualSettingsPrompts.erase(g_manualSettingsPrompts.begin());
            }
            ImGui::EndPopup();
        }
    }

    static void OpenImageFile(AppContext* appCtx, const std::string& filePath)
    {
        // Check if the same file is already open (avoid duplicate windows)
        for (std::size_t i = 0; i < appCtx->imageBits.size(); ++i)
        {
            if (appCtx->imageBits.test(i))
            {
                ImageContext* existing = appCtx->imageContext[i];
                if (existing && existing->path == filePath && existing->imgWindowOpen)
                {
                    LOGI("file already open: %s", filePath.c_str());
                    return;
                }
            }
        }

        // Find free slot
        int slot = findFirstZeroBit(appCtx->imageBits);
        if (slot < 0)
        {
            AppNoticeMessage(_T("Error"), _T("Maximum image window count (256) reached."),
                ImGuiToastType_Error, 3000);
            return;
        }

        appCtx->openPath = filePath;
        ImageContext* imgCtx = new ImageContext();
        // Display every image at its native aspect ratio by default, for both
        // landscape and portrait frames. The controls window can still turn
        // this off to let the image fill the whole view.
        imgCtx->zoomState.maintainAspectRatio = true;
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
        imgCtx->initialSize = ImVec2(frameSize.x * 0.6f, frameSize.y * 0.6f);
        int ret = Image::ImProbe(filePath, imgCtx->width, imgCtx->height,
            imgCtx->channels, imgCtx->format, imgCtx->fileSize);
        imgCtx->hasImageProbed = (ret == 0);
        if (!imgCtx->hasImageProbed)
        {
            // Do not guess dimensions.  The window opens with a default raw
            // format, but LoadImageData stays idle until the user supplies
            // width and height in the menu bar.
            imgCtx->width = 0;
            imgCtx->height = 0;
            imgCtx->channels = 4;
            imgCtx->format = Format::IMAGE_FORMAT_NV12;
            imgCtx->needsManualSettings = true;
            QueueManualSettingsPrompt(imgCtx);
        }
        imgCtx->formatScope = FormatScopeForFormat(imgCtx->format);
        appCtx->imageBits.set(slot);
        appCtx->imageContext[slot] = imgCtx;
        LOGI("open image: %s (slot %d, probed=%d)",
            filePath.c_str(), slot, imgCtx->hasImageProbed ? 1 : 0);

        // Add to recent files list
        AddToRecentFiles(appCtx, filePath);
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
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        HandleDropFiles(paths, mouse.x, mouse.y);
    }

    void HandleDropFiles(const std::vector<std::string>& paths,
        float dropX, float dropY)
    {
        // In Compare Mode the compare window owns drops (it has no viewer
        // windows). Directories are ignored there — panes take files only.
        if (appContext.currentMode == MODE_COMPARE)
        {
            if (appContext.compareCtx != nullptr)
            {
                std::vector<std::string> files;
                files.reserve(paths.size());
                for (const std::string& path : paths)
                    if (!IsDirectoryPath(path) && FileExists(path))
                        files.push_back(path);
                HandleCompareDrop(&appContext, files, dropX, dropY);
            }
            // Never fall back to viewer windows while Compare Mode owns the
            // frame — they would stay hidden and leak until mode changes.
            return;
        }
        OpenImageFiles(paths);
    }
    static void AppNoticeMessage(const char* title, const char* content, ImGuiToastType type, int duration)
    {
        ImGuiToast toast(type, duration);
        toast.set_title(title);
        toast.set_content(content);
        ImGui::InsertNotification(toast);
    }
    void HelpMarker(const char* desc)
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
        static ImVec4 colorHsv(0.23f, 1.0f, 1.0f, 1.0f); // Stored as HSV!
        ImGui::ColorConvertRGBtoHSV(
            color.x, color.y, color.z,
            colorHsv.x, colorHsv.y, colorHsv.z
        );
        ImGui::SetNextItemWidth(w * 1.8f);
        ImGui::ColorEdit4("HSV##1", (float*)&colorHsv,
            ImGuiColorEditFlags_DisplayHSV | ImGuiColorEditFlags_InputHSV | ImGuiColorEditFlags_Float);
        ImGui::End();
    }

    static void RenderAboutWindow(bool* openFlag)
    {
        char winBuf[64];
        snprintf(winBuf, sizeof(winBuf), "%s##about", _T("About ImageViewer"));
        if (!ImGui::Begin(winBuf, openFlag, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::End();
            return;
        }
        IMGUI_APP_MARKER("Help/About ImageViewer");
        // Version + short commit: enough to identify the exact build in a bug
        // report without asking the user to dig through archive names.
        ImGui::Text("ImageViewer v%s (%s)",
            IMAGEVIEWER_VERSION_STRING, IMAGEVIEWER_GIT_COMMIT);

        ImGui::Separator();
        ImGui::TextLinkOpenURL(_T("Donate"), AppLinks::kDonateUrl);
        ImGui::End();
    }

    // Format wall-clock microseconds (Unix epoch) as local HH:MM:SS.mmm.
    static void FormatWallClockUs(long long us, char* buf, size_t bufSize)
    {
        time_t seconds = static_cast<time_t>(us / 1000000LL);
        int millis = static_cast<int>((us % 1000000LL) / 1000LL);
        if (millis < 0) millis = 0;
        struct tm localTm = {};
#ifdef _WIN32
        localtime_s(&localTm, &seconds);
#else
        localtime_r(&seconds, &localTm);
#endif
        snprintf(buf, bufSize, "%02d:%02d:%02d.%03d",
                 localTm.tm_hour, localTm.tm_min, localTm.tm_sec, millis);
    }

    // ---- Plugin performance (IVP_OP_QUERY_PERF) ----
    // Plugin timers are read through an ordinary invoke, so a query shares the
    // sandbox's call serialization with real work. Polling therefore runs on a
    // background thread and the window only reads a cache: a two second super
    // resolution job must not freeze the UI, and the UI must not queue a query
    // behind that job either.
    struct PluginPerfPanel
    {
        std::mutex mutex;
        std::map<std::string, Plugins::PluginPerfSnapshot> snapshots;
        std::map<std::string, std::string> errors;
        std::set<std::string> resetRequests;
        std::thread worker;
        std::atomic<bool> running{ false };

        void Start()
        {
            if (running.exchange(true))
                return;
            worker = std::thread([this]() { Loop(); });
        }

        void Stop()
        {
            if (!running.exchange(false))
                return;
            if (worker.joinable())
                worker.join();
        }

        void RequestReset(const std::string& id)
        {
            std::lock_guard<std::mutex> lock(mutex);
            resetRequests.insert(id);
        }

        // Copies the cached snapshot. Returns false when nothing has parsed yet
        // and reports why the last poll failed, if it did.
        bool Copy(const std::string& id, Plugins::PluginPerfSnapshot& snapshot,
            std::string& error)
        {
            std::lock_guard<std::mutex> lock(mutex);
            const auto failure = errors.find(id);
            if (failure != errors.end())
                error = failure->second;
            const auto it = snapshots.find(id);
            if (it == snapshots.end() || !it->second.Valid())
                return false;
            snapshot = it->second;
            error.clear();
            return true;
        }

        void Poll()
        {
            const std::vector<Plugins::PluginInfo> infos =
                Plugins::GetPluginRegistry().Snapshot();
            for (const Plugins::PluginInfo& info : infos)
            {
                // Only a live host is polled: EnsureHost on an unavailable
                // plugin would spawn a sandbox from a background timer.
                if (!info.hasPerfQuery || !info.available)
                    continue;

                bool reset = false;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    const auto it = resetRequests.find(info.id);
                    if (it != resetRequests.end())
                    {
                        reset = true;
                        resetRequests.erase(it);
                    }
                }

                Plugins::PerfQueryOptions options;
                options.reset = reset;
                Plugins::PluginPerfSnapshot snapshot;
                std::string error;
                if (Plugins::GetImagePluginClient().QueryPerf(options, snapshot,
                        error, info.id))
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    snapshots[info.id] = snapshot;
                    errors.erase(info.id);
                }
                else
                {
                    // Keep the last good snapshot: a busy or reloading plugin
                    // must not blank the table.
                    std::lock_guard<std::mutex> lock(mutex);
                    errors[info.id] = error;
                }
            }
        }

    private:
        void Loop()
        {
            while (running.load())
            {
                Poll();
                for (int i = 0; i < 10 && running.load(); ++i)
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
    };

    static PluginPerfPanel g_pluginPerfPanel;

    // One section inside the perf window: per plugin, the aggregates the plugin
    // reported plus a timeline of its most recent calls.
    static void RenderPluginPerfSection()
    {
        g_pluginPerfPanel.Start();

        const std::vector<Plugins::PluginInfo> infos =
            Plugins::GetPluginRegistry().Snapshot();
        bool sawLive = false;
        bool sawReported = false;
        for (const Plugins::PluginInfo& info : infos)
        {
            if (!info.available)
                continue;
            sawLive = true;

            ImGui::PushID(info.id.c_str());
            ImGui::Text("%s %s (pid %u)",
                info.name.empty() ? info.id.c_str() : info.name.c_str(),
                info.version.c_str(), info.childPid);
            if (!info.hasPerfQuery)
            {
                ImGui::TextDisabled("%s",
                    _T("This plugin does not report performance"));
                ImGui::PopID();
                ImGui::Separator();
                continue;
            }
            sawReported = true;

            ImGui::SameLine();
            if (ImGui::SmallButton(_T("Reset")))
                g_pluginPerfPanel.RequestReset(info.id);

            Plugins::PluginPerfSnapshot snapshot;
            std::string error;
            if (!g_pluginPerfPanel.Copy(info.id, snapshot, error))
            {
                ImGui::TextDisabled("%s", error.empty()
                    ? _T("no snapshot yet") : error.c_str());
                ImGui::PopID();
                ImGui::Separator();
                continue;
            }

            if (ImGui::BeginTable("pluginPerf", 7,
                    ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                    ImGuiTableFlags_ScrollY, ImVec2(0, 0)))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn(_T("Op"),
                    ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn(_T("Count"),
                    ImGuiTableColumnFlags_WidthFixed, 70.0f);
                ImGui::TableSetupColumn(_T("Avg (ms)"),
                    ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn(_T("Min (ms)"),
                    ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn(_T("Max (ms)"),
                    ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn(_T("GPU (ms)"),
                    ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn(_T("Failed"),
                    ImGuiTableColumnFlags_WidthFixed, 60.0f);
                ImGui::TableHeadersRow();
                for (const Plugins::PluginPerfOp& op : snapshot.ops)
                {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    if (op.name.empty())
                    {
                        char opcodeText[32];
                        snprintf(opcodeText, sizeof(opcodeText), "op %u",
                            op.opcode);
                        ImGui::TextUnformatted(opcodeText);
                    }
                    else
                    {
                        ImGui::TextUnformatted(op.name.c_str());
                    }
                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%llu", (unsigned long long)op.count);
                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%.2f", op.AverageUs() / 1000.0);
                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%.2f", op.minUs / 1000.0);
                    ImGui::TableSetColumnIndex(4);
                    ImGui::Text("%.2f", op.maxUs / 1000.0);
                    ImGui::TableSetColumnIndex(5);
                    if (snapshot.gpuTiming && op.gpuTotalUs > 0.0)
                        ImGui::Text("%.2f",
                            op.gpuTotalUs / 1000.0 / static_cast<double>(
                                op.count != 0 ? op.count : 1));
                    else
                        ImGui::TextDisabled("-");
                    ImGui::TableSetColumnIndex(6);
                    ImGui::Text("%llu", (unsigned long long)op.failures);
                }
                if (snapshot.ops.empty())
                {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextDisabled(_T("no calls recorded yet"));
                }
                ImGui::EndTable();
            }

            // Timeline of the retained calls, oldest to newest. Plugin clocks
            // are not the host's, so the x axis is "sample order", not wall
            // time: only the durations are comparable across processes.
            if (!snapshot.samples.empty())
            {
                std::vector<float> timeline;
                const size_t first = snapshot.samples.size() > 120
                    ? snapshot.samples.size() - 120 : 0;
                float peak = 0.0f;
                for (size_t i = first; i < snapshot.samples.size(); ++i)
                {
                    const float ms = static_cast<float>(
                        snapshot.samples[i].durationUs) / 1000.0f;
                    timeline.push_back(ms);
                    if (ms > peak)
                        peak = ms;
                }
                char overlay[64];
                snprintf(overlay, sizeof(overlay), "%zu samples, peak %.1f ms",
                    timeline.size(), peak);
                ImGui::PlotLines("##pluginPerfTimeline", timeline.data(),
                    static_cast<int>(timeline.size()), 0, overlay, 0.0f,
                    peak > 0.0f ? peak * 1.1f : 1.0f, ImVec2(0, 60));
            }

            if (snapshot.truncated)
                ImGui::TextDisabled("%s", _T("sample ring was truncated"));
            if (snapshot.droppedSamples != 0)
                ImGui::TextDisabled("%llu samples dropped",
                    (unsigned long long)snapshot.droppedSamples);

            ImGui::PopID();
            ImGui::Separator();
        }

        if (!sawLive)
            ImGui::TextDisabled("%s", _T("No plugin registered"));
        else if (!sawReported)
            ImGui::TextDisabled("%s",
                _T("This plugin does not report performance"));
    }

    static void RenderPerfWindow(bool* openFlag)
    {
        if (!ImGui::Begin(_T("Perf Stats"), openFlag))
        {
            ImGui::End();
            return;
        }

        // Collection and trace export are controlled here so the window is
        // the single place to manage performance monitoring.
        bool statsOn = ImageUtils::PerfIsEnabled() != 0;
        if (ImGui::Checkbox(_T("Enable Perf Stats"), &statsOn))
        {
            ImageUtils::PerfSetEnabled(statsOn ? 1 : 0);
            appContext.perfStats = statsOn;
        }
        ImGui::SameLine();
        bool traceOn = ImageUtils::PerfTraceIsActive() != 0;
        if (ImGui::Checkbox(_T("Export to File"), &traceOn))
        {
            if (traceOn)
            {
                if (ImageUtils::PerfTraceStart("perf_trace.json") != 0)
                    traceOn = false;
            }
            else
            {
                ImageUtils::PerfTraceStop();
            }
            appContext.perfTraceRec = traceOn;
        }

        ImGui::Text("Stats: %s | Trace: %s%s",
                    ImageUtils::PerfIsEnabled() ? "ON" : "OFF",
                    ImageUtils::PerfTraceIsActive() ? "recording -> perf_trace.json" : "off",
                    "");
        ImGui::SameLine();
        if (ImGui::SmallButton(_T("Reset")))
            ImageUtils::PerfReset();

        const int kMaxRows = 512;
        static ImageUtils::PerfEvent events[kMaxRows];
        int count = ImageUtils::PerfGetEvents(events, kMaxRows);

        if (ImGui::BeginTable("perfEvents", 5,
                              ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                              ImGuiTableFlags_ScrollY,
                              ImVec2(0, 0)))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn(_T("Index"), ImGuiTableColumnFlags_WidthFixed, 60.0f);
            ImGui::TableSetupColumn(_T("Name"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(_T("Start"), ImGuiTableColumnFlags_WidthFixed, 110.0f);
            ImGui::TableSetupColumn(_T("End"), ImGuiTableColumnFlags_WidthFixed, 110.0f);
            ImGui::TableSetupColumn(_T("Duration (ms)"), ImGuiTableColumnFlags_WidthFixed, 90.0f);
            ImGui::TableHeadersRow();
            for (int i = 0; i < count; ++i)
            {
                char startBuf[32];
                char endBuf[32];
                FormatWallClockUs(events[i].startUs, startBuf, sizeof(startBuf));
                FormatWallClockUs(events[i].endUs, endBuf, sizeof(endBuf));
                const double durationMs =
                    (events[i].endUs - events[i].startUs) / 1000.0;
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::Text("%llu", (unsigned long long)events[i].index);
                ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(events[i].name);
                ImGui::TableSetColumnIndex(2); ImGui::TextUnformatted(startBuf);
                ImGui::TableSetColumnIndex(3); ImGui::TextUnformatted(endBuf);
                ImGui::TableSetColumnIndex(4); ImGui::Text("%.3f", durationMs);
            }
            if (count == 0)
            {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextDisabled(_T("no events yet - operate with Perf Stats or Export to File on"));
            }
            ImGui::EndTable();
        }

        ImGui::Separator();
        if (ImGui::CollapsingHeader(_T("Plugin performance"),
                ImGuiTreeNodeFlags_DefaultOpen))
        {
            RenderPluginPerfSection();
        }
        ImGui::End();
    }

    // ---- Mode helpers ----
    static bool TrySetMode(AppContext* appCtx, AppMode mode)
    {
        appCtx->currentMode = mode;
        return true;
    }

    // ---- Plugin license view ----
    // The sandbox verifies the license before every INVOKE, so this section is
    // informational only: it shows the file the plugin will read. That file is
    // parsed once per plugin and re-parsed on demand, because an open submenu
    // must not touch the disk every frame.
    struct PluginLicenseCacheEntry
    {
        std::string modulePath;
        PluginLicenseInfo license;
    };
    static std::map<std::string, PluginLicenseCacheEntry> g_pluginLicenseCache;

    static void InvalidatePluginLicense(const std::string& pluginId)
    {
        g_pluginLicenseCache.erase(pluginId);
    }

    // Returns the cached license, re-reading it when the plugin module moved or
    // `refresh` is set. The reference stays valid across a refresh: the entry is
    // updated in place.
    static const PluginLicenseInfo& CachedPluginLicense(
        const Plugins::PluginInfo& info, const PluginLicenseFile& descriptor,
        bool refresh)
    {
        PluginLicenseCacheEntry& entry = g_pluginLicenseCache[info.id];
        if (refresh || entry.modulePath != info.path ||
            entry.license.path.empty())
        {
            entry.modulePath = info.path;
            entry.license = ReadPluginLicense(info.path, descriptor);
        }
        return entry.license;
    }

    static void RenderPluginLicenseSection(const Plugins::PluginInfo& info,
        const PluginLicenseFile& descriptor)
    {
        if (!ImGui::BeginMenu(_T("License")))
            return;

        const ImVec4 okColor(0.45f, 0.9f, 0.45f, 1.0f);
        const ImVec4 badColor(1.0f, 0.45f, 0.35f, 1.0f);

        // Refresh sits at the top so the click is applied before the values of
        // this frame are drawn.
        if (ImGui::MenuItem(_T("Refresh")))
            CachedPluginLicense(info, descriptor, true);
        const PluginLicenseInfo& lic =
            CachedPluginLicense(info, descriptor, false);

        ImGui::Separator();
        if (lic.found)
            ImGui::TextColored(okColor, "%s", _T("License file found"));
        else
            ImGui::TextColored(badColor, "%s", _T("License file not found"));
        ImGui::TextDisabled("%s", lic.path.c_str());
        if (lic.fromEnv)
            ImGui::TextDisabled(_T("Source: %s"), descriptor.envVar);

        ImGui::Separator();
        ImGui::Text(_T("Product: %s"),
            lic.product.empty() ? "-" : lic.product.c_str());
        ImGui::Text(_T("Licensee: %s"),
            lic.licensee.empty() ? "-" : lic.licensee.c_str());
        ImGui::Text(_T("Version: %s"),
            lic.version.empty() ? "-" : lic.version.c_str());
        ImGui::Text(_T("Issued: %s"),
            lic.issued.empty() ? "-" : lic.issued.c_str());
        // Unknown type values fall through i18n and render as written, so a
        // future type is still visible instead of collapsing into "-".
        ImGui::Text(_T("Type: %s"),
            lic.type.empty() ? "-" : _T(lic.type.c_str()));
        const char* expiresText = lic.expires.c_str();
        if (lic.expires.empty())
        {
            // A term license without expires is malformed; show "-" rather
            // than suggesting the license is perpetual.
            expiresText = lic.type == "term" ? "-" : _T("perpetual");
        }
        ImGui::Text(_T("Expires: %s"), expiresText);
        if (lic.sizeBytes != 0)
        {
            ImGui::Text(_T("Size: %llu bytes"),
                static_cast<unsigned long long>(lic.sizeBytes));
        }
        if (!lic.modified.empty())
            ImGui::Text(_T("Modified: %s"), lic.modified.c_str());

        if (!lic.error.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, badColor);
            ImGui::TextWrapped("%s", lic.error.c_str());
            ImGui::PopStyleColor();
        }

        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Text,
            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", _T("Signature and expiry are verified by the "
            "plugin at run time; this page only shows the license file."));
        ImGui::PopStyleColor();
        ImGui::EndMenu();
    }

    static void RenderWindowMenuBar(AppContext* appCtx)
    {
        if (ImGui::BeginMainMenuBar())
        {
            if (ImGui::BeginMenu(_T("File")))
            {
                IMGUI_APP_MARKER("Menu/File");
                //RenderWindowMenuBarFileOption(appCtx);
                if (ImGui::MenuItem(_T("Open"), _T("Ctrl+O")))
                {
                    IGFD::FileDialogConfig config;
                    const std::string lastDir = GetDirectoryFromFilePath(appCtx->openPath);
                    config.path = IsDirectoryPath(lastDir) ? lastDir : ".";
                    config.countSelectionMax = 0;
                    ImGuiFileDialog::Instance()->OpenDialog("ChooseFileDlgKey", _T("Choose Files"), ".*", config);
                }
                if (ImGui::MenuItem(_T("Save"), _T("Ctrl+S"))) {}
                if (ImGui::MenuItem(_T("Save As.."))) {}
                if (ImGui::BeginMenu(_T("Recent Files")))
                {
                    // --- Recent files list ---
                    if (!appCtx->recentFiles.empty())
                    {
                        for (size_t i = 0; i < appCtx->recentFiles.size(); i++)
                        {
                            std::string fileName = ImageUtils::GetFileName(appCtx->recentFiles[i]);
                            std::string label = std::to_string(i + 1) + ". " + fileName;
                            // Check if file still exists on disk
                            bool exists = FileExists(appCtx->recentFiles[i]);
                            if (ImGui::MenuItem(label.c_str(), nullptr, false, exists))
                            {
                                OpenImageFile(appCtx, appCtx->recentFiles[i]);
                            }
                            if (ImGui::BeginItemTooltip())
                            {
                                ImGui::TextUnformatted(appCtx->recentFiles[i].c_str());
                                ImGui::EndTooltip();
                            }
                        }
                    }
                    ImGui::Separator();
                    if (ImGui::MenuItem(_T("Clear Recent Files")))
                    {
                        appCtx->recentFiles.clear();
                    }
                    ImGui::EndMenu();
                }
                ImGui::Separator();
                if (ImGui::MenuItem(_T("Quit"), _T("Alt+F4"))) {
                    appCtx->appStatus = AppStatus::STATUS_QUIT;
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Settings")))
            {
                IMGUI_APP_MARKER("Menu/Settings");
                if (ImGui::BeginMenu(_T("Background")))
                {
                    IMGUI_APP_MARKER("Memu/Background");
                    bool isDark = (appCtx->theme == THEME_DARK);
                    bool isLight = (appCtx->theme == THEME_LIGHT);
                    bool isClassic = (appCtx->theme == THEME_CLASSIC);
                    if (ImGui::MenuItem(_T("Dark"), nullptr, &isDark))
                    {
                        appCtx->theme = THEME_DARK;
                        ApplyTheme(THEME_DARK);
                    }
                    if (ImGui::MenuItem(_T("Light"), nullptr, &isLight))
                    {
                        appCtx->theme = THEME_LIGHT;
                        ApplyTheme(THEME_LIGHT);
                    }
                    if (ImGui::MenuItem(_T("Classic"), nullptr, &isClassic))
                    {
                        appCtx->theme = THEME_CLASSIC;
                        ApplyTheme(THEME_CLASSIC);
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(_T("FontSize")))
                {
                    IMGUI_APP_MARKER("Memu/FontSize");
#define MAX_FONT_SIZE_CNT 12
                    int sz[MAX_FONT_SIZE_CNT] = { 10,11,12,13,14,15,16,17,18,19,20,21 };
                    float oldFontSize = appCtx->showFontSize;
                    for (int i = 0; i < MAX_FONT_SIZE_CNT; i++)
                    {
                        bool isSelected = (int(appCtx->showFontSize) == sz[i]);
                        char buffer[64];
                        sprintf(buffer, "%d", sz[i]);
                        ImGui::MenuItem(buffer, "", &isSelected);
                        if (isSelected)
                            appCtx->showFontSize = 1.0 * sz[i];
                    }
                    float fontScale = appCtx->showFontSize / oldFontSize;
                    if (fontScale != 1.0f)
                    {
                        float factor = appCtx->showFontSize / DEFAULT_FONT_SIZE;
                        ImGuiIO& io = ImGui::GetIO();
                        io.FontGlobalScale = factor;
                        ImGuiStyle& style = ImGui::GetStyle();
                        style.ScaleAllSizes(factor);
                        LOGI("font size %.1f, show font size %.1f\n",
                            ImGui::GetFontSize(), appCtx->showFontSize);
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
            if (ImGui::BeginMenu(_T("View")))
            {
                IMGUI_APP_MARKER("Menu/View");
                ImGui::MenuItem(_T("Perf Stats Window"), "", &appCtx->showPerf);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Mode")))
            {
                IMGUI_APP_MARKER("Menu/Mode");
                bool isViewer = (appCtx->currentMode == MODE_VIEWER);
                bool isCompare = (appCtx->currentMode == MODE_COMPARE);
                if (ImGui::MenuItem(_T("Viewer Mode"), "", &isViewer))
                    TrySetMode(appCtx, MODE_VIEWER);
                if (ImGui::MenuItem(_T("Compare Mode"), "", &isCompare))
                    TrySetMode(appCtx, MODE_COMPARE);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Batch")))
            {
                IMGUI_APP_MARKER("Menu/Batch");
                // Batch processing runs on the CPU except the watermark, which
                // is an imagegl plugin op and is gated on that capability.
                bool isFmt = (appCtx->currentMode == MODE_BATCH_FMTTRANS);
                bool isScale = (appCtx->currentMode == MODE_BATCH_SCALE);
                bool isPost = (appCtx->currentMode == MODE_BATCH_POST);
                bool isRename = (appCtx->currentMode == MODE_BATCH_RENAME);
                bool isWatermark =
                    (appCtx->currentMode == MODE_BATCH_WATERMARK);
                if (ImGui::MenuItem(_T("Batch Format Trans"), "", &isFmt))
                    TrySetMode(appCtx, MODE_BATCH_FMTTRANS);
                if (ImGui::MenuItem(_T("Batch Scale"), "", &isScale))
                    TrySetMode(appCtx, MODE_BATCH_SCALE);
                // Post-process has no CPU path: without the plugin op the batch
                // could only fail per file, so the entry stays disabled.
                const bool postReady =
                    Plugins::GetImagePluginClient().Available() &&
                    Plugins::GetImagePluginClient().HasOp(IVP_OP_POSTPROCESS);
                if (ImGui::MenuItem(_T("Batch Post-process"), "",
                        &isPost, postReady))
                    TrySetMode(appCtx, MODE_BATCH_POST);
                if (ImGui::MenuItem(_T("Batch Rename"), "", &isRename))
                    TrySetMode(appCtx, MODE_BATCH_RENAME);
                if (ImGui::MenuItem(_T("Batch Watermark"), "",
                        &isWatermark))
                    TrySetMode(appCtx, MODE_BATCH_WATERMARK);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Image Accelerate")))
            {
                IMGUI_APP_MARKER("Menu/Image Accelerate");
                Plugins::ImagePluginClient& plugin =
                    Plugins::GetImagePluginClient();
                const bool pluginReady = plugin.Available();
                const bool scaleReady =
                    pluginReady && plugin.HasOp(IVP_OP_SCALE);
                const bool restoreReady =
                    pluginReady && plugin.HasOp(IVP_OP_RESTORE);
                const bool sdr2hdrReady =
                    pluginReady && plugin.HasOp(IVP_OP_SDR2HDR);
                const bool hdr2sdrReady =
                    pluginReady && plugin.HasOp(IVP_OP_HDR2SDR);
                // A greyed menu with no explanation reads as a broken feature.
                // The client keeps the discovery/spawn failure reason, so show
                // it together with the path it looked in, and offer a reload so
                // dropping the DLL in while the app runs does not force a
                // restart. Reload stays hidden while the plugin is alive: a
                // running job may still hold the current sandbox.
                if (!pluginReady)
                {
                    const std::string& why = plugin.LastError();
                    ImGui::TextDisabled("%s", why.empty()
                        ? _T("Image plugin unavailable") : why.c_str());
                    ImGui::TextDisabled("%s",
                        _T("Configure plugins/plugins.conf or put imagegl_plugin.dll in plugins/imagegl next to the app"));
                    if (ImGui::MenuItem(_T("Reload image plugins")))
                        plugin.ReloadPlugin();
                    ImGui::Separator();
                }
                bool isSuperRes = (appCtx->currentMode == MODE_SUPER_RES);
                if (ImGui::MenuItem(_T("Upscale to 4K"), "", &isSuperRes,
                    scaleReady))
                    TrySetMode(appCtx, MODE_SUPER_RES);
                bool isRestore = (appCtx->currentMode == MODE_RESTORE);
                if (ImGui::MenuItem(_T("Restore"), "", &isRestore,
                    restoreReady))
                    TrySetMode(appCtx, MODE_RESTORE);
                bool isSdr2Hdr = (appCtx->currentMode == MODE_SDR2HDR);
                if (ImGui::MenuItem(_T("SDR to HDR"), "", &isSdr2Hdr,
                    sdr2hdrReady))
                    TrySetMode(appCtx, MODE_SDR2HDR);
                bool isHdr2Sdr = (appCtx->currentMode == MODE_HDR2SDR);
                if (ImGui::MenuItem(_T("HDR to SDR"), "", &isHdr2Sdr,
                    hdr2sdrReady))
                    TrySetMode(appCtx, MODE_HDR2SDR);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Plugin")))
            {
                IMGUI_APP_MARKER("Menu/Plugin");
                // A list of plugins, not a panel for one fixed plugin: every
                // entry below is one plugin instance and gets its own submenu,
                // so a second plugin only has to register itself. Nothing here
                // changes pipeline behaviour - the entry points stay in Image
                // Accelerate / Batch, so the menus cannot disagree.
                const std::vector<Plugins::PluginInfo> plugins =
                    Plugins::GetPluginRegistry().Snapshot();
                const ImVec4 okColor(0.45f, 0.9f, 0.45f, 1.0f);
                const ImVec4 badColor(1.0f, 0.45f, 0.35f, 1.0f);
                if (plugins.empty())
                {
                    ImGui::TextDisabled("%s", _T("No plugin registered"));
                }

                struct PluginOpRow
                {
                    uint32_t opcode;
                    const char* label;
                };
                static const PluginOpRow kOpRows[] = {
                    { IVP_OP_SCALE, "GPU Scale (Anime4K)" },
                    { IVP_OP_RESTORE, "Restore" },
                    { IVP_OP_DENOISE, "Bilateral Denoise" },
                    { IVP_OP_DEBLUR, "Deblur" },
                    { IVP_OP_POSTPROCESS, "Post-process" },
                    { IVP_OP_WATERMARK, "Watermark" },
                    { IVP_OP_SDR2HDR, "SDR to HDR" },
                    { IVP_OP_HDR2SDR, "HDR to SDR" },
                    { IVP_OP_FORMAT_CONVERT, "Format Convert" },
                };

                bool anyUnavailable = false;
                for (const Plugins::PluginInfo& info : plugins)
                {
                    if (!info.available)
                        anyUnavailable = true;
                    const char* display = info.name.empty()
                        ? info.id.c_str() : info.name.c_str();
                    char label[256];
                    snprintf(label, sizeof(label), "%s (%s)##plugin_%s",
                        display,
                        info.available ? _T("loaded") : _T("unavailable"),
                        info.id.c_str());
                    if (!ImGui::BeginMenu(label))
                        continue;

                    if (info.available)
                    {
                        ImGui::TextColored(okColor, "%s",
                            _T("Status: loaded"));
                    }
                    else
                    {
                        ImGui::TextColored(badColor, "%s",
                            _T("Status: unavailable"));
                        if (!info.error.empty())
                            ImGui::TextDisabled("%s", info.error.c_str());
                        else
                            ImGui::TextDisabled("%s",
                                _T("Image plugin unavailable"));
                    }

                    ImGui::Separator();
                    ImGui::Text(_T("Name: %s"),
                        info.name.empty() ? "-" : info.name.c_str());
                    ImGui::Text(_T("Version: %s"),
                        info.version.empty() ? "-" : info.version.c_str());
                    ImGui::Text(_T("Priority: %d"), info.priority);
                    if (info.available)
                    {
                        ImGui::Text(_T("ABI / protocol: %u / %u"),
                            info.abiVersion, info.protocolVersion);
                        ImGui::Text(_T("Sandbox PID: %u"), info.childPid);
                    }
                    ImGui::Text(_T("Capabilities: 0x%08X"),
                        info.capabilities);
                    if (ImGui::BeginMenu(_T("Paths")))
                    {
                        ImGui::TextDisabled("%s",
                            info.path.empty() ? _T("not found")
                                : info.path.c_str());
                        if (!info.sandboxPath.empty())
                            ImGui::TextDisabled("%s",
                                info.sandboxPath.c_str());
                        ImGui::EndMenu();
                    }

                    ImGui::Separator();
                    ImGui::TextDisabled("%s", _T("Capabilities"));
                    for (const PluginOpRow& row : kOpRows)
                    {
                        const bool has = info.available && row.opcode > 0 &&
                            row.opcode <= 31 &&
                            (info.capabilities &
                                (1u << (row.opcode - 1))) != 0;
                        ImGui::TextColored(has ? okColor : badColor,
                            "%s  %s", has ? _T("on") : _T("off"),
                            _T(row.label));
                    }

                    const PluginLicenseFile* licenseFile =
                        FindPluginLicenseFile(info.id);
                    if (licenseFile != nullptr)
                    {
                        ImGui::Separator();
                        RenderPluginLicenseSection(info, *licenseFile);
                    }

                    ImGui::Separator();
                    ImGui::BeginDisabled(!info.reload);
                    if (ImGui::MenuItem(_T("Reload")) && info.reload)
                    {
                        info.reload();
                        // The license file may have been fixed while running;
                        // a reload is the natural point to look at it again.
                        InvalidatePluginLicense(info.id);
                    }
                    ImGui::EndDisabled();
                    ImGui::EndMenu();
                }
                if (anyUnavailable)
                {
                    ImGui::Separator();
                    ImGui::TextDisabled("%s",
                        _T("Configure plugins/plugins.conf or put imagegl_plugin.dll in plugins/imagegl next to the app"));
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Debug")))
            {
                IMGUI_APP_MARKER("Menu/Debug");
                ImGui::MenuItem(_T("Show FPS"), "", &appCtx->showFps);
#ifndef NDEBUG
                if (ImGui::MenuItem(_T("Log to File"), "", &appCtx->enableLogToFile)) {
                    SetLogOutputMode(appCtx->enableLogToFile ? LOG_OUTPUT_FILE : LOG_OUTPUT_NONE);
                }
#endif
                //ImGui::MenuItem(_T("ColorPicker"), "", &appCtx->showAppColorPicker);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(_T("Help")))
            {
                IMGUI_APP_MARKER("Help");
                ImGui::MenuItem(_T("About ImageViewer"), NULL, &appCtx->showAbout);
                ImGui::EndMenu();
            }

            // Right-aligned status text: FPS + compact perf summary
            {
                char rightText[256] = {};
                if (appCtx->showFps)
                {
                    ImGuiIO& io = ImGui::GetIO();
                    snprintf(rightText, sizeof(rightText), "FPS: %.1f (%.3f ms)",
                             io.Framerate, 1000.0f / io.Framerate);
                }
                if (appCtx->perfStats)
                {
                    ImageUtils::PerfStatItem items[64];
                    int n = ImageUtils::PerfGetStats(items, 64);
                    char perfPart[128] = {};
                    for (int i = 0; i < n; ++i)
                    {
                        if (strcmp(items[i].name, "convert.total") == 0 ||
                            strcmp(items[i].name, "scale.total") == 0)
                        {
                            snprintf(perfPart, sizeof(perfPart), " | %s %.2f ms",
                                     items[i].name, items[i].stat.lastMs);
                            break;
                        }
                    }
                    if (perfPart[0] == 0)
                        snprintf(perfPart, sizeof(perfPart), " | perf ON (%d slots)", n);
                    size_t len = strlen(rightText);
                    snprintf(rightText + len, sizeof(rightText) - len, "%s", perfPart);
                }
                if (rightText[0])
                {
                    float textWidth = ImGui::CalcTextSize(rightText).x;
                    ImGui::SameLine(ImGui::GetWindowWidth() - textWidth - ImGui::GetStyle().ItemSpacing.x);
                    ImGui::TextUnformatted(rightText);
                }
            }

            ImGui::EndMainMenuBar();
        }
        // display
        if (ImGuiFileDialog::Instance()->IsOpened("ChooseFileDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("ChooseFileDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize())) {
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
    const char* FormatCapabilitySuffix(int format)
    {
        bool readable = Format::IsFormatReadable(format);
        bool writable = Format::IsFormatWritable(format);
        if (readable && writable) return " (RW)";
        if (readable)             return " (R)";
        if (writable)             return " (W)";
        return "";
    }

    static void ApplyManualImageSettings(ImageContext* imgCtx)
    {
        imgCtx->manualSettingsValid = ValidateManualImageSize(imgCtx);
        imgCtx->needsManualSettings = false;
        imgCtx->hasImageProbed = false;
        imgCtx->hasImageLoaded = false;
        imgCtx->image = Image::Mat(0, 0, 0);
        imgCtx->oriImage = Image::Mat();
        imgCtx->hbd = Image::ImageBuffer();
        imgCtx->hbdColor = Image::ImageColorInfo();

        // Width/height/format changed: drop the cached frames and recompute
        // the frame count for native multi-frame files.
        imgCtx->frameCount = 0;
        imgCtx->currentFrame = 0;
        imgCtx->frameBatchStart = -1;
        imgCtx->pendingFrame = -1;
        imgCtx->frameCache.clear();
        if (imgCtx->manualSettingsValid &&
            !Format::IsNormalFormat(imgCtx->format) &&
            imgCtx->width > 0 && imgCtx->height > 0 && imgCtx->fileSize > 0)
        {
            const unsigned int frameBytes = Format::CalculateImageSize(
                static_cast<unsigned int>(imgCtx->width),
                static_cast<unsigned int>(imgCtx->height), imgCtx->format);
            if (frameBytes != 0 && imgCtx->fileSize % frameBytes == 0)
            {
                unsigned long frames = imgCtx->fileSize / frameBytes;
                if (frames > 0x7fffffffUL)
                    frames = 0x7fffffffUL;
                imgCtx->frameCount = static_cast<int>(frames);
            }
        }

        if (imgCtx->isLoading)
            imgCtx->cancelLoad = true;
    }

    static void RenderImageSettingMenu(ImageContext* imgCtx)
    {
        IMGUI_APP_MARKER("Image/Settings");
        char wStr[128] = "";
        char wHint[128] = "";
        char hStr[128] = "";
        char hHint[128] = "";
        bool imgSizeChanged = false;
        sprintf(wHint, "%d", imgCtx->width);
        sprintf(hHint, "%d", imgCtx->height);

        // Right-align the width/height/format controls in the menu bar. The
        // format combo width follows its preview text so long raw format
        // names are not clipped, and the labels drawn after every framed
        // item are part of the group width as well.
        const ImGuiStyle& style = ImGui::GetStyle();
        const float helpWidth = ImGui::CalcTextSize("(?)").x;
        const float inputWidth = 60.0f;
        const float minComboWidth = 120.0f;
        float scopeWidth = 88.0f;
        const float menuBarOffset = style.WindowPadding.x > style.ItemSpacing.x
            ? style.WindowPadding.x : style.ItemSpacing.x;
        const float rightBoundary = ImGui::GetWindowWidth() - menuBarOffset;
        const float currentX = ImGui::GetCursorPosX();

        std::vector<int> allFormatItems = Format::QueryReadableFormats();
        std::vector<int> items = BuildScopeFormatList(allFormatItems,
            imgCtx->formatScope, imgCtx->format);
        std::string comboPreviewValue = Format::MapFormatToString(imgCtx->format)
            + FormatCapabilitySuffix(imgCtx->format);
        const float comboTextWidth = ImGui::CalcTextSize(
            comboPreviewValue.c_str()).x;
        const float comboArrowWidth = ImGui::GetFrameHeight();
        float comboWidth = ImMax(minComboWidth,
            comboTextWidth + comboArrowWidth + style.FramePadding.x * 2.0f);

        auto labelWidth = [&](const char* label)
        {
            const float width = ImGui::CalcTextSize(label).x;
            return width > 0.0f ? style.ItemInnerSpacing.x + width : 0.0f;
        };
        const char* formatLabel = _T("format");
        const float labelsWidth = labelWidth(_T("width"))
            + labelWidth(_T("height")) + labelWidth(formatLabel);

        auto fixedGroupWidth = [&](bool showHelp)
        {
            const int itemCount = showHelp ? 7 : 4;
            return inputWidth * 2.0f + scopeWidth + labelsWidth
                + (showHelp ? helpWidth * 3.0f : 0.0f)
                + style.ItemSpacing.x * (itemCount - 1);
        };

        bool showHelpMarkers = true;
        float fixedWidth = fixedGroupWidth(true);
        float groupStartX = rightBoundary - fixedWidth - comboWidth;
        if (groupStartX < currentX)
        {
            // Not enough room to keep the whole group right-aligned. Drop
            // the help markers first and shrink the format preview to the
            // remaining space so the format label stays inside the window.
            showHelpMarkers = false;
            fixedWidth = fixedGroupWidth(false);
            groupStartX = currentX;
            float availableComboWidth =
                rightBoundary - groupStartX - fixedWidth;
            if (availableComboWidth < 40.0f)
            {
                scopeWidth = 64.0f;
                fixedWidth = fixedGroupWidth(false);
                availableComboWidth =
                    rightBoundary - groupStartX - fixedWidth;
            }
            comboWidth = ImClamp(comboWidth, 40.0f,
                ImMax(40.0f, availableComboWidth));
        }
        ImGui::SameLine(groupStartX);
        ImGui::SetNextItemWidth(scopeWidth);
        RenderFormatScopeCombo("##imageFormatScope", &imgCtx->formatScope,
            allFormatItems, imgCtx->format, scopeWidth);
        items = BuildScopeFormatList(allFormatItems, imgCtx->formatScope,
            imgCtx->format);

        ImGui::SameLine();
        ImGui::SetNextItemWidth(inputWidth);
        ImGui::InputTextWithHint(_T("width"), wHint, wStr, IM_COUNTOF(wStr), ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::IsItemDeactivatedAfterEdit() && strlen(wStr))
        {
            imgCtx->width = atoi(wStr);
            imgSizeChanged = true;
        }
        if (showHelpMarkers)
        {
            ImGui::SameLine(); HelpMarker(
                _T("image width here\n"));
        }
        ImGui::SetNextItemWidth(inputWidth);
        ImGui::InputTextWithHint(_T("height"), hHint, hStr, IM_COUNTOF(hStr), ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::IsItemDeactivatedAfterEdit() && strlen(hStr))
        {
            imgCtx->height = atoi(hStr);
            imgSizeChanged = true;
        }
        if (showHelpMarkers)
        {
            ImGui::SameLine(); HelpMarker(
                _T("image height here\n"));
        }
        ImGui::SetNextItemWidth(comboWidth);
        static ImGuiComboFlags flags = 0;
        flags &= ~(ImGuiComboFlags_HeightMask_ & ~ImGuiComboFlags_HeightRegular);
        if (ImGui::BeginCombo(formatLabel, comboPreviewValue.c_str(), flags))
        {
            for (int n = 0; n < items.size(); n++)
            {
                const bool is_selected = (items[n] == imgCtx->format);
                std::string str = Format::MapFormatToString(items[n])
                    + FormatCapabilitySuffix(items[n]);
                if (ImGui::Selectable(str.c_str(), is_selected))
                {
                    imgCtx->format = items[n];
                    imgCtx->curSelectedIdx = Format::GetFormatIndexIn(
                        allFormatItems, items[n]);
                    imgSizeChanged = true;
                }

                // Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
                if (is_selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        else
        {
            ImGui::SetItemTooltip("%s", comboPreviewValue.c_str());
        }
        if (showHelpMarkers)
        {
            ImGui::SameLine(); HelpMarker(_T("image format here\n"));
        }
        if (imgSizeChanged)
        {
            ApplyManualImageSettings(imgCtx);
        }
    }

    // ========================================================================
    // Image Trans window helpers
    // ========================================================================
    static std::string FmtTransTrim(const std::string& s)
    {
        size_t start = 0;
        while (start < s.size() && (s[start] == ' ' || s[start] == '\t'))
            ++start;
        size_t end = s.size();
        while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t'))
            --end;
        return s.substr(start, end - start);
    }

    static std::string FmtTransFileStem(const std::string& path)
    {
        std::string name = ImageUtils::GetFileName(path);
        const size_t dot = name.find_last_of('.');
        if (dot != std::string::npos && dot > 0)
            name = name.substr(0, dot);
        return name;
    }

    static std::string FmtTransExtension(int format)
    {
        std::vector<std::string> exts = Format::GetExtensionsFromFormat(format);
        if (!exts.empty())
            return exts.front();
        std::string name = Format::MapFormatToString(format);
        std::transform(name.begin(), name.end(), name.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return name.empty() ? std::string("bin") : name;
    }

    static std::string FmtTransJoinPath(const std::string& dir,
        const std::string& name)
    {
        if (dir.empty())
            return name;
#ifdef _WIN32
        const char sep = '\\';
#else
        const char sep = '/';
#endif
        const char last = dir[dir.size() - 1];
        if (last == '/' || last == '\\')
            return dir + name;
        return dir + sep + name;
    }

    static std::string FmtTransNormalizePath(std::string path)
    {
        // Collapse a leading "./" (or ".\\" on Windows) so "photo.png" and
        // ".\\photo.png" compare equal.
        for (;;)
        {
            if (path.size() >= 2 && path[0] == '.' && path[1] == '/')
                path.erase(0, 2);
#ifdef _WIN32
            else if (path.size() >= 2 && path[0] == '.' && path[1] == '\\')
                path.erase(0, 2);
#endif
            else
                break;
        }
#ifdef _WIN32
        for (char& c : path)
        {
            if (c == '/')
                c = '\\';
            c = static_cast<char>(
                std::tolower(static_cast<unsigned char>(c)));
        }
#endif
        return path;
    }

    static bool FmtTransSamePath(const std::string& a, const std::string& b)
    {
        return FmtTransNormalizePath(a) == FmtTransNormalizePath(b);
    }

    static std::string FmtTransAutoFileName(const ImageContext* imgCtx,
        int format)
    {
        std::string stem = FmtTransFileStem(imgCtx->path);
        if (stem.empty())
            stem = "output";
        const std::string ext = FmtTransExtension(format);
        std::string name = stem + "." + ext;
        if (FmtTransSamePath(FmtTransJoinPath(imgCtx->outDir, name),
            imgCtx->path))
            name = stem + "_converted." + ext;
        return name;
    }

    // Strip any directory component and force the selected format's extension.
    static std::string FmtTransNormalizeFileName(const std::string& raw,
        int format)
    {
        std::string name = ImageUtils::GetFileName(raw);
        name = FmtTransTrim(name);
        const size_t dot = name.find_last_of('.');
        if (dot != std::string::npos && dot > 0)
            name = name.substr(0, dot);
        name = FmtTransTrim(name);
        if (name.empty())
            name = "output";
        return name + "." + FmtTransExtension(format);
    }

    static bool FmtTransFileNameValid(const std::string& name)
    {
        if (name.empty())
            return false;
#ifdef _WIN32
        return name.find_first_of("<>:\"/\\|?*") == std::string::npos;
#else
        return name.find('/') == std::string::npos;
#endif
    }

    static bool FmtTransValidateOutput(const ImageContext* imgCtx, int format,
        std::string& outPath, std::string& error)
    {
        outPath.clear();
        if (imgCtx->outDir.empty() || !IsDirectoryPath(imgCtx->outDir))
        {
            error = _T("Output directory does not exist");
            return false;
        }
        if (imgCtx->outFileName.empty())
        {
            error = _T("File name is empty");
            return false;
        }
        if (!FmtTransFileNameValid(imgCtx->outFileName))
        {
            error = _T("Invalid file name");
            return false;
        }
        outPath = FmtTransJoinPath(imgCtx->outDir, imgCtx->outFileName);
        if (FmtTransSamePath(outPath, imgCtx->path))
        {
            error = _T("Output path matches the source image");
            return false;
        }
        return true;
    }

    static std::string FmtTransFormatBytes(long long bytes)
    {
        if (bytes < 0)
            return std::string("-");
        static const char* units[] = { "B", "KB", "MB", "GB", "TB" };
        double value = static_cast<double>(bytes);
        int unit = 0;
        while (value >= 1024.0 && unit < 4)
        {
            value /= 1024.0;
            ++unit;
        }
        char buf[64];
        if (unit == 0)
            snprintf(buf, sizeof(buf), "%lld %s", bytes, units[unit]);
        else
            snprintf(buf, sizeof(buf), "%.2f %s", value, units[unit]);
        return std::string(buf);
    }

    static void FmtTransOpenFolder(const std::string& dir)
    {
        if (dir.empty())
            return;
#ifdef _WIN32
        // Paths are UTF-8; convert before handing them to the shell.
        int len = MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, nullptr, 0);
        if (len <= 0)
            return;
        std::wstring wide(static_cast<size_t>(len), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, &wide[0], len);
        ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, nullptr,
            SW_SHOWNORMAL);
#elif defined(__APPLE__)
        std::string quoted = "'";
        for (char c : dir)
        {
            if (c == '\'')
                quoted += "'\\''";
            else
                quoted += c;
        }
        quoted += "'";
        // `open` is the macOS equivalent of xdg-open.
        std::string cmd = "open " + quoted + " >/dev/null 2>&1 &";
        std::system(cmd.c_str());
#else
        std::string quoted = "'";
        for (char c : dir)
        {
            if (c == '\'')
                quoted += "'\\''";
            else
                quoted += c;
        }
        quoted += "'";
        std::string cmd = "xdg-open " + quoted + " >/dev/null 2>&1 &";
        std::system(cmd.c_str());
#endif
    }

    static void RenderFmtTransSettingWindow(ImageContext* imgCtx)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 windowPos = ImVec2(frameSize.x * 0.60f, frameSize.y * 0.10f);
        ImVec2 windowSize = ImVec2(540.0f, 640.0f);
        if (windowPos.x + windowSize.x > frameSize.x)
            windowPos.x = IM_MAX(20.0f, frameSize.x - windowSize.x - 20.0f);
        if (windowPos.y + windowSize.y > frameSize.y)
            windowPos.y = IM_MAX(20.0f, frameSize.y - windowSize.y - 20.0f);
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        // Older sessions may have persisted a window too short to show the
        // result actions; clamp it so the buttons remain reachable.
        ImGui::SetNextWindowSizeConstraints(ImVec2(480.0f, 620.0f),
            ImVec2(FLT_MAX, FLT_MAX));

        char winBuf[160];
        snprintf(winBuf, sizeof(winBuf), "%s - ImageID %d##formatTrans%d",
            _T("Format Trans Window"), imgCtx->imageID, imgCtx->imageID);
        if (!ImGui::Begin(winBuf, &imgCtx->formatTransOpen))
        {
            ImGui::End();
            return;
        }
        IMGUI_APP_MARKER("Image/FormatTrans");

        const ImVec4 okColor(0.35f, 0.85f, 0.45f, 1.0f);
        const ImVec4 errColor(0.95f, 0.35f, 0.35f, 1.0f);
        const ImVec4 warnColor(1.0f, 0.75f, 0.20f, 1.0f);
        const ImVec4 mutedColor =
            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);

        // ---- Source ----
        ImGui::SeparatorText(_T("Source"));
        if (ImGui::BeginTable("##fmtTransSrc", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("File"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextWrapped("%s",
                ImageUtils::GetFileName(imgCtx->path).c_str());

            char sizeBuf[64];
            snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                imgCtx->width, imgCtx->height);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Size"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(sizeBuf);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(
                Format::MapFormatToString(imgCtx->format).c_str());

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Channels"));
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%d", imgCtx->channels);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("File size"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(imgCtx->fileSize > 0
                ? FmtTransFormatBytes(
                    static_cast<long long>(imgCtx->fileSize)).c_str()
                : "-");
            ImGui::EndTable();
        }

        ImGui::Spacing();

        // ---- Output settings ----
        ImGui::SeparatorText(_T("Output Settings"));
        std::vector<int> items = Format::QueryWritableFormats();
        if (items.empty())
        {
            ImGui::TextColored(errColor, "%s",
                _T("No writable formats available"));
            ImGui::End();
            return;
        }
        // First open: prefer the source format (so normal pictures stay
        // openable) and fall back to PNG. Raw formats are never picked
        // implicitly because they have no header to reopen from.
        if (imgCtx->outFileName.empty())
        {
            int preferred = -1;
            if (Format::IsNormalFormat(imgCtx->format)
                && Format::IsFormatWritable(imgCtx->format))
                preferred = Format::GetFormatIndexIn(items, imgCtx->format);
            if (preferred < 0)
                preferred = Format::GetFormatIndexIn(items,
                    Format::IMAGE_FORMAT_PNG);
            if (preferred >= 0)
                imgCtx->curOutIdx = preferred;
        }
        if (imgCtx->curOutIdx < 0 || imgCtx->curOutIdx >= (int)items.size())
            imgCtx->curOutIdx = 0;
        int format = items[imgCtx->curOutIdx];

        // First open: default to the source directory and a matching name.
        if (imgCtx->outFileName.empty())
        {
            if (imgCtx->outDir.empty() || imgCtx->outDir == ".")
                imgCtx->outDir = GetDirectoryFromFilePath(imgCtx->path);
            imgCtx->outFileName = FmtTransAutoFileName(imgCtx, format);
            imgCtx->outFileNameAuto = true;
            imgCtx->lastFmtTransFormat = format;
        }
        else if (imgCtx->lastFmtTransFormat != format)
        {
            if (imgCtx->outFileNameAuto)
                imgCtx->outFileName = FmtTransAutoFileName(imgCtx, format);
            imgCtx->lastFmtTransFormat = format;
        }

        bool browseRequested = false;
        const bool running = imgCtx->fmtTrans.running.load();

        // Inputs are locked while a job is running so the displayed path and
        // format always describe the job that is actually in flight.
        ImGui::BeginDisabled(running);
        if (ImGui::BeginTable("##fmtTransOut", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format Scope"));
            ImGui::TableSetColumnIndex(1);
            RenderFormatScopeCombo("##fmtTransScope", &imgCtx->fmtTransScope,
                items, format, -1.0f);

            std::vector<int> scopeItems = BuildScopeFormatList(items,
                imgCtx->fmtTransScope, format);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format"));
            ImGui::TableSetColumnIndex(1);
            ImGui::SetNextItemWidth(-1.0f);
            static ImGuiComboFlags comboFlags = 0;
            comboFlags &= ~(ImGuiComboFlags_HeightMask_
                & ~ImGuiComboFlags_HeightRegular);
            std::string comboPreview = Format::MapFormatToString(format)
                + FormatCapabilitySuffix(format);
            if (ImGui::BeginCombo("##fmtTransFormat",
                comboPreview.c_str(), comboFlags))
            {
                for (int n = 0; n < (int)scopeItems.size(); ++n)
                {
                    const bool selected = (format == scopeItems[n]);
                    std::string label = Format::MapFormatToString(scopeItems[n])
                        + FormatCapabilitySuffix(scopeItems[n]);
                    if (ImGui::Selectable(label.c_str(), selected))
                    {
                        imgCtx->curOutIdx = Format::GetFormatIndexIn(
                            items, scopeItems[n]);
                    }
                    if (selected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            format = items[imgCtx->curOutIdx];
            if (format != imgCtx->lastFmtTransFormat)
            {
                // The extension always follows the target format; only the
                // base name is preserved when the user typed a custom one.
                if (imgCtx->outFileNameAuto)
                    imgCtx->outFileName = FmtTransAutoFileName(imgCtx, format);
                else
                    imgCtx->outFileName =
                        FmtTransNormalizeFileName(imgCtx->outFileName, format);
                imgCtx->lastFmtTransFormat = format;
            }
            imgCtx->lastOutIdx = imgCtx->curOutIdx;
            ImGui::SameLine();
            HelpMarker(_T("image format here\n"));

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Directory"));
            ImGui::TableSetColumnIndex(1);
            {
                const float browseWidth = 96.0f;
                char dirBuf[512];
                snprintf(dirBuf, sizeof(dirBuf), "%s", imgCtx->outDir.c_str());
                ImGui::SetNextItemWidth(
                    -(browseWidth + ImGui::GetStyle().ItemSpacing.x));
                ImGui::InputText("##fmtTransDir", dirBuf, sizeof(dirBuf),
                    ImGuiInputTextFlags_ElideLeft);
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    std::string dir = FmtTransTrim(dirBuf);
                    if (!dir.empty())
                        imgCtx->outDir = dir;
                }
                ImGui::SameLine();
                if (ImGui::Button(_T("Browse##fmtTransDir"),
                    ImVec2(browseWidth, 0.0f)))
                    browseRequested = true;
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("File name"));
            ImGui::TableSetColumnIndex(1);
            {
                char nameBuf[256];
                snprintf(nameBuf, sizeof(nameBuf), "%s",
                    imgCtx->outFileName.c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##fmtTransName", nameBuf, sizeof(nameBuf),
                    ImGuiInputTextFlags_ElideLeft);
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    imgCtx->outFileName =
                        FmtTransNormalizeFileName(nameBuf, format);
                    imgCtx->outFileNameAuto = false;
                }
            }

            std::string finalPath;
            std::string pathError;
            const bool pathValid =
                FmtTransValidateOutput(imgCtx, format, finalPath, pathError);
            if (pathValid)
                imgCtx->outFile = finalPath;

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Final path"));
            ImGui::TableSetColumnIndex(1);
            ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
            ImGui::TextWrapped("%s",
                finalPath.empty() ? "-" : finalPath.c_str());
            ImGui::PopStyleColor();

            ImGui::EndTable();
        }
        ImGui::EndDisabled();

        std::string finalPath;
        std::string pathError;
        const bool pathValid =
            FmtTransValidateOutput(imgCtx, format, finalPath, pathError);
        if (pathValid)
            imgCtx->outFile = finalPath;
        else
            ImGui::TextColored(errColor, "%s", pathError.c_str());

        char dlgKey[64];
        snprintf(dlgKey, sizeof(dlgKey), "FmtTransDirDlg_%d", imgCtx->imageID);
        if (ImGuiFileDialog::Instance()->IsOpened(dlgKey))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (browseRequested)
        {
            IGFD::FileDialogConfig config;
            config.path = imgCtx->outDir.empty() ? "." : imgCtx->outDir;
            ImGuiFileDialog::Instance()->OpenDialog(dlgKey,
                _T("Choose Directory"), nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->Display(dlgKey,
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                std::string dir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
                if (!dir.empty())
                    imgCtx->outDir = dir;
            }
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::Spacing();

        // ---- Actions / progress ----
        // The decoded display Mat is the reliable "loaded" signal; oriImage
        // may still hold data from a previous load after a reload failure.
        const bool hasSource = !imgCtx->image.Empty();
        const bool canStart = pathValid && !running
            && !imgCtx->isLoading && hasSource;

        if (running)
        {
            const int progress = imgCtx->fmtTrans.progress.load();
            ImGui::ProgressBar(progress / 100.0f,
                ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));
            ImGui::TextColored(warnColor, "%s", _T("Converting..."));
            ImGui::SameLine();
            ImGui::Text("%d%%", progress);
            if (ImGui::Button(_T("Cancel")))
                CancelFmtTrans(imgCtx);
        }
        else
        {
            ImGui::BeginDisabled(!canStart);
            if (ImGui::Button(_T("Image Trans")))
            {
                // Pick the conversion source: an exact-format match wins,
                // then the decoded image for file formats / the original
                // data for raw formats.
                Image::Mat src;
                if (imgCtx->image.Format() == format)
                    src = imgCtx->image;
                else if (imgCtx->oriImage.Format() == format)
                    src = imgCtx->oriImage;
                else if (Format::IsNormalFormat(imgCtx->format))
                    src = imgCtx->image;
                else
                    src = imgCtx->oriImage;
                if (src.Empty())
                    src = imgCtx->image.Empty()
                        ? imgCtx->oriImage : imgCtx->image;

                if (src.Empty())
                {
                    AppNoticeMessage(_T("Failed"),
                        _T("Source image is not available"),
                        ImGuiToastType_Error, 3000);
                }
                else
                {
                    StartFmtTrans(imgCtx, src, format, finalPath);
                    LOGI("Image Trans started: %s -> %s\n",
                        imgCtx->path.c_str(), finalPath.c_str());
                }
            }
            ImGui::EndDisabled();
        }
        if (!canStart && !running)
        {
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            {
                if (!pathValid)
                    ImGui::SetTooltip("%s", pathError.c_str());
                else if (!hasSource)
                    ImGui::SetTooltip("%s",
                        _T("Source image is not available"));
                else if (imgCtx->isLoading)
                    ImGui::SetTooltip("%s", _T("Image is still loading"));
            }
        }

        ImGui::Spacing();

        // ---- Result ----
        ImGui::SeparatorText(_T("Result"));
        const FmtTransResult& result = imgCtx->fmtTransResult;
        if (running)
        {
            ImGui::TextColored(warnColor, "%s", _T("Converting..."));
        }
        else if (!result.valid)
        {
            ImGui::TextColored(mutedColor, "%s", _T("No conversion yet"));
        }
        else if (result.success)
        {
            ImGui::TextColored(okColor, "%s", _T("Success"));
            if (ImGui::BeginTable("##fmtTransResult", 2,
                ImGuiTableFlags_SizingFixedFit))
            {
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                    92.0f);
                ImGui::TableSetupColumn("",
                    ImGuiTableColumnFlags_WidthStretch);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Output"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextWrapped("%s", result.outPath.c_str());

                char sizeBuf[64];
                snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                    result.outWidth, result.outHeight);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Size"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(sizeBuf);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Format"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(
                    Format::MapFormatToString(result.dstFormat).c_str());

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("File size"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(
                    FmtTransFormatBytes(result.outBytes).c_str());

                if (result.srcBytes > 0 && result.outBytes >= 0)
                {
                    const double pct = static_cast<double>(
                        result.outBytes - result.srcBytes) * 100.0
                        / static_cast<double>(result.srcBytes);
                    char changeBuf[160];
                    snprintf(changeBuf, sizeof(changeBuf), "%s -> %s (%+.1f%%)",
                        FmtTransFormatBytes(result.srcBytes).c_str(),
                        FmtTransFormatBytes(result.outBytes).c_str(), pct);
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(_T("Change"));
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(changeBuf);
                }

                char elapsedBuf[64];
                snprintf(elapsedBuf, sizeof(elapsedBuf), "%.1f ms",
                    result.elapsedMs);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Elapsed"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(elapsedBuf);

                ImGui::EndTable();
            }

            if (ImGui::Button(_T("Copy Path")))
                ImGui::SetClipboardText(result.outPath.c_str());
            ImGui::SameLine();
            const bool openable = Format::IsNormalFormat(result.dstFormat);
            ImGui::BeginDisabled(!openable || !FileExists(result.outPath));
            if (ImGui::Button(_T("Open Result")))
                OpenImageFile(&appContext, result.outPath);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)
                && !openable)
                ImGui::SetTooltip("%s",
                    _T("Raw formats cannot be opened directly"));
            ImGui::SameLine();
            if (ImGui::Button(_T("Open Folder")))
                FmtTransOpenFolder(GetDirectoryFromFilePath(result.outPath));

            const bool stale = !FmtTransSamePath(result.outPath, finalPath)
                || result.dstFormat != format
                || result.srcPath != imgCtx->path
                || result.srcFormat != imgCtx->format
                || result.srcWidth != imgCtx->width
                || result.srcHeight != imgCtx->height;
            if (stale)
                ImGui::TextColored(warnColor, "%s",
                    _T("Settings changed since last conversion"));
        }
        else if (result.cancelled)
        {
            ImGui::TextColored(warnColor, "%s", _T("Cancelled"));
        }
        else
        {
            ImGui::TextColored(errColor, "%s", _T("Failed"));
            ImGui::TextWrapped("%s", result.error.empty()
                ? _T("Unknown error") : result.error.c_str());
            if (ImGui::Button(_T("Copy")))
                ImGui::SetClipboardText(result.error.c_str());
        }

        ImGui::End();
    }
    static void RenderDenoiseWindow(ImageContext* imgCtx)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 windowPos = ImVec2(frameSize.x * 0.60f, frameSize.y * 0.10f);
        ImVec2 windowSize = ImVec2(540.0f, 560.0f);
        if (windowPos.x + windowSize.x > frameSize.x)
            windowPos.x = IM_MAX(20.0f, frameSize.x - windowSize.x - 20.0f);
        if (windowPos.y + windowSize.y > frameSize.y)
            windowPos.y = IM_MAX(20.0f, frameSize.y - windowSize.y - 20.0f);
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(480.0f, 480.0f),
            ImVec2(FLT_MAX, FLT_MAX));

        char winBuf[160];
        snprintf(winBuf, sizeof(winBuf), "%s - ImageID %d##denoise%d",
            _T("Denoise Window"), imgCtx->imageID, imgCtx->imageID);
        if (!ImGui::Begin(winBuf, &imgCtx->denoiseOpen))
        {
            ImGui::End();
            return;
        }
        IMGUI_APP_MARKER("Image/Denoise");

        const ImVec4 okColor(0.35f, 0.85f, 0.45f, 1.0f);
        const ImVec4 errColor(0.95f, 0.35f, 0.35f, 1.0f);
        const ImVec4 warnColor(1.0f, 0.75f, 0.20f, 1.0f);
        const ImVec4 mutedColor =
            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);

        // ---- Source ----
        ImGui::SeparatorText(_T("Source"));
        if (ImGui::BeginTable("##denoiseSrc", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("File"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextWrapped("%s",
                ImageUtils::GetFileName(imgCtx->path).c_str());

            char sizeBuf[64];
            snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                imgCtx->width, imgCtx->height);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Size"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(sizeBuf);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(
                Format::MapFormatToString(imgCtx->format).c_str());

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Channels"));
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%d", imgCtx->channels);

            ImGui::EndTable();
        }

        ImGui::Spacing();

        const bool running = imgCtx->denoise.IsRunning();
        const bool hasSource = !imgCtx->image.Empty();
        int effectiveFormat = imgCtx->denoiseFormat != 0
            ? imgCtx->denoiseFormat : imgCtx->format;
        std::string outPath = BuildDenoiseOutputPath(imgCtx->path,
            imgCtx->denoiseOutDir, effectiveFormat);

        // ---- Settings ----
        ImGui::SeparatorText(_T("Denoise Settings"));
        ImGui::BeginDisabled(running);

        static const char* const kAlgoNames[] = {
            "Average", "Median", "Gaussian",
            "Bilateral (GPU) - Mean", "Bilateral (GPU) - Median",
            "Bilateral (GPU) - Mode"
        };
        static const int kAlgoCodes[] = {
            DENOISE_ALGO_AVERAGE, DENOISE_ALGO_MEDIAN, DENOISE_ALGO_GAUSSIAN,
            DENOISE_ALGO_GPU_MEAN, DENOISE_ALGO_GPU_MEDIAN,
            DENOISE_ALGO_GPU_MODE
        };
        int algoIdx = 0;
        for (int i = 0; i < IM_COUNTOF(kAlgoCodes); ++i)
        {
            if (kAlgoCodes[i] == imgCtx->denoiseAlgorithm)
            {
                algoIdx = i;
                break;
            }
        }
        if (ImGui::BeginTable("##denoiseSettings", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Algorithm"));
            ImGui::TableSetColumnIndex(1);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::Combo("##denoiseAlgorithm", &algoIdx, kAlgoNames,
                IM_COUNTOF(kAlgoNames)))
            {
                imgCtx->denoiseAlgorithm = kAlgoCodes[algoIdx];
            }
            if (imgCtx->denoiseAlgorithm >= DENOISE_ALGO_GPU_MEAN)
            {
                Plugins::ImagePluginClient& denoisePlugin =
                    Plugins::GetImagePluginClient();
                if (!denoisePlugin.Available() ||
                    !denoisePlugin.HasOp(IVP_OP_DENOISE))
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                        _T("GPU denoise unavailable - falls back to Average"));
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format Scope"));
            ImGui::TableSetColumnIndex(1);
            RenderFormatScopeCombo("##denoiseScope", &imgCtx->denoiseScope,
                appContext.writableFormats, imgCtx->denoiseFormat, -1.0f);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output Format"));
            ImGui::TableSetColumnIndex(1);
            {
                const std::vector<int>& writable = appContext.writableFormats;
                const std::vector<int> scopeItems = BuildScopeFormatList(
                    writable, imgCtx->denoiseScope, imgCtx->denoiseFormat);
                const int itemCount = 1 + static_cast<int>(scopeItems.size());
                if (imgCtx->denoiseFormat != 0)
                {
                    int found = -1;
                    for (int i = 0; i < (int)scopeItems.size(); ++i)
                    {
                        if (scopeItems[static_cast<size_t>(i)]
                            == imgCtx->denoiseFormat)
                        {
                            found = i;
                            break;
                        }
                    }
                    if (found < 0)
                        imgCtx->denoiseFormat = 0;
                }
                int formatIdx = 0;
                if (imgCtx->denoiseFormat != 0)
                {
                    for (int i = 0; i < (int)scopeItems.size(); ++i)
                    {
                        if (scopeItems[static_cast<size_t>(i)]
                            == imgCtx->denoiseFormat)
                        {
                            formatIdx = i + 1;
                            break;
                        }
                    }
                }
                std::string preview;
                if (formatIdx <= 0)
                    preview = _T("Same as source");
                else
                {
                    const int format =
                        scopeItems[static_cast<size_t>(formatIdx - 1)];
                    preview = Format::MapFormatToString(format)
                        + FormatCapabilitySuffix(format);
                }
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::BeginCombo("##denoiseFormat", preview.c_str()))
                {
                    for (int item = 0; item < itemCount; ++item)
                    {
                        const bool selected = formatIdx == item;
                        std::string label;
                        if (item == 0)
                            label = _T("Same as source");
                        else
                        {
                            const int format = scopeItems[
                                static_cast<size_t>(item - 1)];
                            label = Format::MapFormatToString(format)
                                + FormatCapabilitySuffix(format);
                        }
                        if (ImGui::Selectable(label.c_str(), selected))
                        {
                            imgCtx->denoiseFormat = item == 0
                                ? 0 : scopeItems[static_cast<size_t>(item - 1)];
                            formatIdx = item;
                        }
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Directory"));
            ImGui::TableSetColumnIndex(1);
            {
                if (imgCtx->denoiseOutDir.empty())
                {
                    imgCtx->denoiseOutDir =
                        GetDirectoryFromFilePath(imgCtx->path);
                }
                const float browseWidth = 96.0f;
                char dirBuf[512];
                snprintf(dirBuf, sizeof(dirBuf), "%s",
                    imgCtx->denoiseOutDir.c_str());
                ImGui::SetNextItemWidth(
                    -(browseWidth + ImGui::GetStyle().ItemSpacing.x));
                ImGui::InputText("##denoiseOutDir", dirBuf, sizeof(dirBuf),
                    ImGuiInputTextFlags_ElideLeft);
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    imgCtx->denoiseOutDir = FmtTransTrim(dirBuf);
                }
                ImGui::SameLine();
                if (ImGui::Button(_T("Browse##denoiseOutDir"),
                    ImVec2(browseWidth, 0.0f)))
                {
                    char dlgKey[64];
                    snprintf(dlgKey, sizeof(dlgKey), "DenoiseDirDlg_%d",
                        imgCtx->imageID);
                    IGFD::FileDialogConfig config;
                    config.path = imgCtx->denoiseOutDir.empty()
                        ? "." : imgCtx->denoiseOutDir;
                    ImGuiFileDialog::Instance()->OpenDialog(dlgKey,
                        _T("Choose Directory"), nullptr, config);
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output"));
            ImGui::TableSetColumnIndex(1);
            effectiveFormat = imgCtx->denoiseFormat != 0
                ? imgCtx->denoiseFormat : imgCtx->format;
            outPath = BuildDenoiseOutputPath(imgCtx->path,
                imgCtx->denoiseOutDir, effectiveFormat);
            ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
            ImGui::TextWrapped("%s", outPath.c_str());
            ImGui::PopStyleColor();

            ImGui::EndTable();
        }
        ImGui::EndDisabled();

        char dlgKey[64];
        snprintf(dlgKey, sizeof(dlgKey), "DenoiseDirDlg_%d", imgCtx->imageID);
        if (ImGuiFileDialog::Instance()->IsOpened(dlgKey))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display(dlgKey,
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                std::string dir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
                if (!dir.empty())
                    imgCtx->denoiseOutDir = dir;
            }
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::Spacing();

        // ---- Actions / progress ----
        const bool canStart = hasSource && !running && !imgCtx->isLoading;
        if (running)
        {
            DenoiseResult progress = imgCtx->denoise.SnapshotResult();
            ImGui::ProgressBar(progress.progress / 100.0f,
                ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));
            ImGui::TextColored(warnColor, "%s",
                progress.phaseKey.empty()
                    ? _T("Denoising...") : _T(progress.phaseKey.c_str()));
            if (ImGui::Button(_T("Cancel")))
                imgCtx->denoise.Cancel();
        }
        else
        {
            ImGui::BeginDisabled(!canStart);
            if (ImGui::Button(_T("Start Denoise"), ImVec2(200.0f, 0.0f)))
            {
                // Pick the source Mat: an exact output-format match wins,
                // then the decoded image for file formats / the original
                // data for raw formats (same rule as Image Trans).
                DenoiseSettings settings;
                settings.inputPath = imgCtx->path;
                settings.outputDir = imgCtx->denoiseOutDir;
                settings.outputFormat = effectiveFormat;
                settings.algorithm = imgCtx->denoiseAlgorithm;

                Image::Mat src;
                if (imgCtx->image.Format() == settings.outputFormat)
                    src = imgCtx->image;
                else if (imgCtx->oriImage.Format() == settings.outputFormat)
                    src = imgCtx->oriImage;
                else if (Format::IsNormalFormat(imgCtx->format))
                    src = imgCtx->image;
                else
                    src = imgCtx->oriImage;
                if (src.Empty())
                {
                    src = imgCtx->image.Empty()
                        ? imgCtx->oriImage : imgCtx->image;
                }

                if (src.Empty())
                {
                    AppNoticeMessage(_T("Failed"),
                        _T("Source image is not available"),
                        ImGuiToastType_Error, 3000);
                }
                else
                {
                    imgCtx->denoiseResult = DenoiseResult();
                    imgCtx->denoise.Start(settings, src, src.Format());
                    LOGI("Denoise started: %s -> %s\n",
                        imgCtx->path.c_str(), outPath.c_str());
                }
            }
            ImGui::EndDisabled();
            if (!canStart && ImGui::IsItemHovered(
                ImGuiHoveredFlags_AllowWhenDisabled))
            {
                if (!hasSource)
                    ImGui::SetTooltip("%s",
                        _T("Source image is not available"));
                else if (imgCtx->isLoading)
                    ImGui::SetTooltip("%s", _T("Image is still loading"));
            }
        }

        ImGui::Spacing();

        // ---- Result ----
        ImGui::SeparatorText(_T("Denoise Result"));
        const DenoiseResult& result = imgCtx->denoiseResult;
        if (running)
        {
            ImGui::TextColored(warnColor, "%s", _T("Denoising..."));
        }
        else if (result.status == JOB_STATUS_IDLE)
        {
            ImGui::TextColored(mutedColor, "%s", _T("No denoise yet"));
        }
        else if (result.status == JOB_STATUS_SUCCESS)
        {
            ImGui::TextColored(okColor, "%s", _T("Success"));
            if (ImGui::BeginTable("##denoiseResult", 2,
                ImGuiTableFlags_SizingFixedFit))
            {
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                    92.0f);
                ImGui::TableSetupColumn("",
                    ImGuiTableColumnFlags_WidthStretch);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Output"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextWrapped("%s", result.outputPath.c_str());

                char sizeBuf[64];
                snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                    result.dstWidth, result.dstHeight);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Size"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(sizeBuf);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Format"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(
                    Format::MapFormatToString(result.dstFormat).c_str());

                ImGui::EndTable();
            }

            if (ImGui::Button(_T("Copy Path")))
                ImGui::SetClipboardText(result.outputPath.c_str());
            ImGui::SameLine();
            const bool openable = Format::IsNormalFormat(result.dstFormat)
                && FileExists(result.outputPath);
            ImGui::BeginDisabled(!openable);
            if (ImGui::Button(_T("Open Result")))
                OpenImageFile(&appContext, result.outputPath);
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button(_T("Open Folder")))
                FmtTransOpenFolder(
                    GetDirectoryFromFilePath(result.outputPath));
        }
        else if (result.status == JOB_STATUS_CANCELLED)
        {
            ImGui::TextColored(warnColor, "%s", _T("Cancelled"));
        }
        else if (result.status == JOB_STATUS_FAILED)
        {
            ImGui::TextColored(errColor, "%s", _T("Failed"));
            ImGui::TextWrapped("%s", result.errorMessage.empty()
                ? _T("Unknown error") : result.errorMessage.c_str());
            if (ImGui::Button(_T("Copy")))
                ImGui::SetClipboardText(result.errorMessage.c_str());
        }

        ImGui::End();
    }

    // Rotate is a CPU-only Operation dialog: ImageProcess::RotateImage remaps
    // 90/180/270 exactly (swapping the output dimensions) and rotates custom
    // angles inside the source-size canvas, filling uncovered corners with
    // black. The worker runs on RGBA8 and converts back to the output format.
    static void RenderRotateWindow(ImageContext* imgCtx)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 windowPos = ImVec2(frameSize.x * 0.60f, frameSize.y * 0.10f);
        ImVec2 windowSize = ImVec2(540.0f, 560.0f);
        if (windowPos.x + windowSize.x > frameSize.x)
            windowPos.x = IM_MAX(20.0f, frameSize.x - windowSize.x - 20.0f);
        if (windowPos.y + windowSize.y > frameSize.y)
            windowPos.y = IM_MAX(20.0f, frameSize.y - windowSize.y - 20.0f);
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(480.0f, 480.0f),
            ImVec2(FLT_MAX, FLT_MAX));

        char winBuf[160];
        snprintf(winBuf, sizeof(winBuf), "%s - ImageID %d##rotate%d",
            _T("Rotate Window"), imgCtx->imageID, imgCtx->imageID);
        if (!ImGui::Begin(winBuf, &imgCtx->rotateOpen))
        {
            ImGui::End();
            return;
        }
        IMGUI_APP_MARKER("Image/Rotate");

        const ImVec4 okColor(0.35f, 0.85f, 0.45f, 1.0f);
        const ImVec4 errColor(0.95f, 0.35f, 0.35f, 1.0f);
        const ImVec4 warnColor(1.0f, 0.75f, 0.20f, 1.0f);
        const ImVec4 mutedColor =
            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);

        // ---- Source ----
        ImGui::SeparatorText(_T("Source"));
        if (ImGui::BeginTable("##rotateSrc", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("File"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextWrapped("%s",
                ImageUtils::GetFileName(imgCtx->path).c_str());

            char sizeBuf[64];
            snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                imgCtx->width, imgCtx->height);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Size"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(sizeBuf);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(
                Format::MapFormatToString(imgCtx->format).c_str());

            ImGui::EndTable();
        }

        ImGui::Spacing();

        const bool running = imgCtx->rotate.IsRunning();
        const bool hasSource = !imgCtx->image.Empty();
        const bool customAngle = imgCtx->rotateAngleIndex == 3;
        const float angle = customAngle
            ? Application::NormalizeRotateAngle(imgCtx->rotateCustomAngle)
            : 90.0f * (imgCtx->rotateAngleIndex + 1);
        int previewW = 0;
        int previewH = 0;
        Application::ComputeRotateOutputSize(imgCtx->width, imgCtx->height,
            angle, previewW, previewH);
        int effectiveFormat = imgCtx->rotateFormat != 0
            ? imgCtx->rotateFormat : imgCtx->format;
        std::string outPath = Application::BuildRotateOutputPath(
            imgCtx->path, imgCtx->rotateOutDir, effectiveFormat);

        // ---- Settings ----
        ImGui::SeparatorText(_T("Rotate Settings"));
        ImGui::BeginDisabled(running);

        static const char* const kAngleNames[] = {
            "Rotate 90 degrees", "Rotate 180 degrees",
            "Rotate 270 degrees", "Custom angle..."
        };
        static const int kAngleCount = IM_COUNTOF(kAngleNames);

        static const char* const kInterpNames[] = {
            "Nearest", "Bilinear", "Bicubic"
        };

        if (ImGui::BeginTable("##rotateSettings", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Angle"));
            ImGui::TableSetColumnIndex(1);
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::Combo("##rotateAngle", &imgCtx->rotateAngleIndex,
                kAngleNames, kAngleCount);
            if (customAngle)
            {
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputFloat("##rotateCustomAngle",
                    &imgCtx->rotateCustomAngle, 1.0f, 15.0f, "%.1f",
                    ImGuiInputTextFlags_None);
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    imgCtx->rotateCustomAngle = Application::NormalizeRotateAngle(
                        imgCtx->rotateCustomAngle);
                }
                ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
                ImGui::TextWrapped("%s",
                    _T("Custom angles rotate inside the original canvas; uncovered corners are filled with black"));
                ImGui::PopStyleColor();
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Interpolation"));
            ImGui::TableSetColumnIndex(1);
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::Combo("##rotateInterpolation",
                &imgCtx->rotateInterpolation, kInterpNames,
                IM_COUNTOF(kInterpNames));
            if (!customAngle)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
                ImGui::TextWrapped("%s",
                    _T("Right angles are an exact pixel remap; interpolation only affects custom angles"));
                ImGui::PopStyleColor();
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format Scope"));
            ImGui::TableSetColumnIndex(1);
            RenderFormatScopeCombo("##rotateScope", &imgCtx->rotateScope,
                appContext.writableFormats, imgCtx->rotateFormat, -1.0f);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output Format"));
            ImGui::TableSetColumnIndex(1);
            {
                const std::vector<int>& writable = appContext.writableFormats;
                const std::vector<int> scopeItems = BuildScopeFormatList(
                    writable, imgCtx->rotateScope, imgCtx->rotateFormat);
                const int itemCount = 1 + static_cast<int>(scopeItems.size());
                if (imgCtx->rotateFormat != 0)
                {
                    int found = -1;
                    for (int i = 0; i < (int)scopeItems.size(); ++i)
                    {
                        if (scopeItems[static_cast<size_t>(i)]
                            == imgCtx->rotateFormat)
                        {
                            found = i;
                            break;
                        }
                    }
                    if (found < 0)
                        imgCtx->rotateFormat = 0;
                }
                int formatIdx = 0;
                if (imgCtx->rotateFormat != 0)
                {
                    for (int i = 0; i < (int)scopeItems.size(); ++i)
                    {
                        if (scopeItems[static_cast<size_t>(i)]
                            == imgCtx->rotateFormat)
                        {
                            formatIdx = i + 1;
                            break;
                        }
                    }
                }
                std::string preview;
                if (formatIdx <= 0)
                    preview = _T("Same as source");
                else
                {
                    const int format =
                        scopeItems[static_cast<size_t>(formatIdx - 1)];
                    preview = Format::MapFormatToString(format)
                        + FormatCapabilitySuffix(format);
                }
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::BeginCombo("##rotateFormat", preview.c_str()))
                {
                    for (int item = 0; item < itemCount; ++item)
                    {
                        const bool selected = formatIdx == item;
                        std::string label;
                        if (item == 0)
                            label = _T("Same as source");
                        else
                        {
                            const int format = scopeItems[
                                static_cast<size_t>(item - 1)];
                            label = Format::MapFormatToString(format)
                                + FormatCapabilitySuffix(format);
                        }
                        if (ImGui::Selectable(label.c_str(), selected))
                        {
                            imgCtx->rotateFormat = item == 0
                                ? 0 : scopeItems[static_cast<size_t>(item - 1)];
                            formatIdx = item;
                        }
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Directory"));
            ImGui::TableSetColumnIndex(1);
            {
                if (imgCtx->rotateOutDir.empty())
                {
                    imgCtx->rotateOutDir =
                        GetDirectoryFromFilePath(imgCtx->path);
                }
                const float browseWidth = 96.0f;
                char dirBuf[512];
                snprintf(dirBuf, sizeof(dirBuf), "%s",
                    imgCtx->rotateOutDir.c_str());
                ImGui::SetNextItemWidth(
                    -(browseWidth + ImGui::GetStyle().ItemSpacing.x));
                ImGui::InputText("##rotateOutDir", dirBuf, sizeof(dirBuf),
                    ImGuiInputTextFlags_ElideLeft);
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    imgCtx->rotateOutDir = FmtTransTrim(dirBuf);
                }
                ImGui::SameLine();
                if (ImGui::Button(_T("Browse##rotateOutDir"),
                    ImVec2(browseWidth, 0.0f)))
                {
                    char dlgKey[64];
                    snprintf(dlgKey, sizeof(dlgKey), "RotateDirDlg_%d",
                        imgCtx->imageID);
                    IGFD::FileDialogConfig config;
                    config.path = imgCtx->rotateOutDir.empty()
                        ? "." : imgCtx->rotateOutDir;
                    ImGuiFileDialog::Instance()->OpenDialog(dlgKey,
                        _T("Choose Directory"), nullptr, config);
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output"));
            ImGui::TableSetColumnIndex(1);
            effectiveFormat = imgCtx->rotateFormat != 0
                ? imgCtx->rotateFormat : imgCtx->format;
            outPath = Application::BuildRotateOutputPath(imgCtx->path,
                imgCtx->rotateOutDir, effectiveFormat);
            ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
            ImGui::TextWrapped("%s", outPath.c_str());
            ImGui::PopStyleColor();

            char sizeBuf[64];
            snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                previewW, previewH);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output Size"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(sizeBuf);

            ImGui::EndTable();
        }
        ImGui::EndDisabled();

        char dlgKey[64];
        snprintf(dlgKey, sizeof(dlgKey), "RotateDirDlg_%d", imgCtx->imageID);
        if (ImGuiFileDialog::Instance()->IsOpened(dlgKey))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display(dlgKey,
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                std::string dir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
                if (!dir.empty())
                    imgCtx->rotateOutDir = dir;
            }
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::Spacing();

        // ---- Actions / progress ----
        const bool canStart = hasSource && !running && !imgCtx->isLoading;
        if (running)
        {
            RotateResult progress = imgCtx->rotate.SnapshotResult();
            ImGui::ProgressBar(progress.progress / 100.0f,
                ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));
            ImGui::TextColored(warnColor, "%s",
                progress.phaseKey.empty()
                    ? _T("Rotating...") : _T(progress.phaseKey.c_str()));
            if (ImGui::Button(_T("Cancel")))
                imgCtx->rotate.Cancel();
        }
        else
        {
            ImGui::BeginDisabled(!canStart);
            if (ImGui::Button(_T("Start Rotate"), ImVec2(200.0f, 0.0f)))
            {
                // Pick the source Mat: an exact output-format match wins,
                // then the decoded image for file formats / the original
                // data for raw formats (same rule as Image Trans).
                RotateSettings settings;
                settings.inputPath = imgCtx->path;
                settings.outputDir = imgCtx->rotateOutDir;
                settings.outputFormat = effectiveFormat;
                settings.angleDegrees = angle;
                settings.interpolation = imgCtx->rotateInterpolation;

                Image::Mat src;
                if (imgCtx->image.Format() == settings.outputFormat)
                    src = imgCtx->image;
                else if (imgCtx->oriImage.Format() == settings.outputFormat)
                    src = imgCtx->oriImage;
                else if (Format::IsNormalFormat(imgCtx->format))
                    src = imgCtx->image;
                else
                    src = imgCtx->oriImage;
                if (src.Empty())
                {
                    src = imgCtx->image.Empty()
                        ? imgCtx->oriImage : imgCtx->image;
                }

                if (src.Empty())
                {
                    AppNoticeMessage(_T("Failed"),
                        _T("Source image is not available"),
                        ImGuiToastType_Error, 3000);
                }
                else
                {
                    imgCtx->rotateResult = RotateResult();
                    imgCtx->rotate.Start(settings, src, src.Format());
                    LOGI("Rotate started: %s angle %.1f -> %s\n",
                        imgCtx->path.c_str(), angle, outPath.c_str());
                }
            }
            ImGui::EndDisabled();
            if (!canStart && ImGui::IsItemHovered(
                ImGuiHoveredFlags_AllowWhenDisabled))
            {
                if (!hasSource)
                    ImGui::SetTooltip("%s",
                        _T("Source image is not available"));
                else if (imgCtx->isLoading)
                    ImGui::SetTooltip("%s", _T("Image is still loading"));
            }
        }

        ImGui::Spacing();

        // ---- Result ----
        ImGui::SeparatorText(_T("Rotate Result"));
        const RotateResult& result = imgCtx->rotateResult;
        if (running)
        {
            ImGui::TextColored(warnColor, "%s", _T("Rotating..."));
        }
        else if (result.status == JOB_STATUS_IDLE)
        {
            ImGui::TextColored(mutedColor, "%s", _T("No rotate yet"));
        }
        else if (result.status == JOB_STATUS_SUCCESS)
        {
            ImGui::TextColored(okColor, "%s", _T("Success"));
            if (ImGui::BeginTable("##rotateResult", 2,
                ImGuiTableFlags_SizingFixedFit))
            {
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                    92.0f);
                ImGui::TableSetupColumn("",
                    ImGuiTableColumnFlags_WidthStretch);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Output"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextWrapped("%s", result.outputPath.c_str());

                char sizeBuf[64];
                snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                    result.dstWidth, result.dstHeight);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Size"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(sizeBuf);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Format"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(
                    Format::MapFormatToString(result.dstFormat).c_str());

                ImGui::EndTable();
            }

            if (ImGui::Button(_T("Copy Path")))
                ImGui::SetClipboardText(result.outputPath.c_str());
            ImGui::SameLine();
            const bool openable = Format::IsNormalFormat(result.dstFormat)
                && FileExists(result.outputPath);
            ImGui::BeginDisabled(!openable);
            if (ImGui::Button(_T("Open Result")))
                OpenImageFile(&appContext, result.outputPath);
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button(_T("Open Folder")))
                FmtTransOpenFolder(
                    GetDirectoryFromFilePath(result.outputPath));
        }
        else if (result.status == JOB_STATUS_CANCELLED)
        {
            ImGui::TextColored(warnColor, "%s", _T("Cancelled"));
        }
        else if (result.status == JOB_STATUS_FAILED)
        {
            ImGui::TextColored(errColor, "%s", _T("Failed"));
            ImGui::TextWrapped("%s", result.errorMessage.empty()
                ? _T("Unknown error") : result.errorMessage.c_str());
            if (ImGui::Button(_T("Copy")))
                ImGui::SetClipboardText(result.errorMessage.c_str());
        }

        ImGui::End();
    }

    // Deblur is the only Operation dialog whose work has no CPU counterpart:
    // ImageViewLib has no deblur filter, so the whole feature lives in the
    // imagegl plugin (Anime4K deblur chain). The dialog therefore leads with the
    // plugin state instead of offering an algorithm list that would silently do
    // nothing.
    static void RenderDeblurWindow(ImageContext* imgCtx)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 windowPos = ImVec2(frameSize.x * 0.60f, frameSize.y * 0.10f);
        ImVec2 windowSize = ImVec2(540.0f, 520.0f);
        if (windowPos.x + windowSize.x > frameSize.x)
            windowPos.x = IM_MAX(20.0f, frameSize.x - windowSize.x - 20.0f);
        if (windowPos.y + windowSize.y > frameSize.y)
            windowPos.y = IM_MAX(20.0f, frameSize.y - windowSize.y - 20.0f);
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(480.0f, 440.0f),
            ImVec2(FLT_MAX, FLT_MAX));

        char winBuf[160];
        snprintf(winBuf, sizeof(winBuf), "%s - ImageID %d##deblur%d",
            _T("Deblur Window"), imgCtx->imageID, imgCtx->imageID);
        if (!ImGui::Begin(winBuf, &imgCtx->deblurOpen))
        {
            ImGui::End();
            return;
        }
        IMGUI_APP_MARKER("Image/Deblur");

        const ImVec4 okColor(0.35f, 0.85f, 0.45f, 1.0f);
        const ImVec4 errColor(0.95f, 0.35f, 0.35f, 1.0f);
        const ImVec4 warnColor(1.0f, 0.75f, 0.20f, 1.0f);
        const ImVec4 mutedColor =
            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);

        // ---- Source ----
        ImGui::SeparatorText(_T("Source"));
        if (ImGui::BeginTable("##deblurSrc", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("File"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextWrapped("%s",
                ImageUtils::GetFileName(imgCtx->path).c_str());

            char sizeBuf[64];
            snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                imgCtx->width, imgCtx->height);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Size"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(sizeBuf);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(
                Format::MapFormatToString(imgCtx->format).c_str());

            ImGui::EndTable();
        }

        ImGui::Spacing();

        const bool running = imgCtx->deblur.IsRunning();
        const bool hasSource = !imgCtx->image.Empty();
        Plugins::ImagePluginClient& deblurPlugin =
            Plugins::GetImagePluginClient();
        const bool deblurReady = deblurPlugin.Available() &&
            deblurPlugin.HasOp(IVP_OP_DEBLUR);
        if (!deblurReady)
        {
            ImGui::TextColored(errColor, "%s",
                _T("Deblur requires the imagegl plugin"));
            const std::string& why = deblurPlugin.LastError();
            if (!why.empty())
            {
                ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
                ImGui::TextWrapped("%s", why.c_str());
                ImGui::PopStyleColor();
            }
            ImGui::TextWrapped("%s",
                _T("Configure plugins/plugins.conf or put imagegl_plugin.dll in plugins/imagegl next to the app"));
        }

        int effectiveFormat = imgCtx->deblurFormat != 0
            ? imgCtx->deblurFormat : imgCtx->format;
        std::string outPath = BuildDeblurOutputPath(imgCtx->path,
            imgCtx->deblurOutDir, effectiveFormat);

        // ---- Settings ----
        ImGui::SeparatorText(_T("Deblur Settings"));
        ImGui::BeginDisabled(running);

        static const char* const kModeNames[] = { "Original", "DoG" };
        static const int kModeCodes[] = {
            IVP_DEBLUR_ORIGINAL, IVP_DEBLUR_DOG
        };
        int modeIdx = 0;
        for (int i = 0; i < IM_COUNTOF(kModeCodes); ++i)
        {
            if (kModeCodes[i] == imgCtx->deblurMode)
            {
                modeIdx = i;
                break;
            }
        }
        if (ImGui::BeginTable("##deblurSettings", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Mode"));
            ImGui::TableSetColumnIndex(1);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::Combo("##deblurMode", &modeIdx, kModeNames,
                IM_COUNTOF(kModeNames)))
            {
                imgCtx->deblurMode = kModeCodes[modeIdx];
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output Format"));
            ImGui::TableSetColumnIndex(1);
            {
                const std::vector<int>& writable = appContext.writableFormats;
                const int itemCount = 1 + static_cast<int>(writable.size());
                if (imgCtx->deblurFormat != 0 &&
                    Format::GetFormatIndexIn(writable, imgCtx->deblurFormat) < 0)
                {
                    imgCtx->deblurFormat = 0;
                }
                int formatIdx = 0;
                if (imgCtx->deblurFormat != 0)
                {
                    for (int i = 0; i < (int)writable.size(); ++i)
                    {
                        if (writable[static_cast<size_t>(i)]
                            == imgCtx->deblurFormat)
                        {
                            formatIdx = i + 1;
                            break;
                        }
                    }
                }
                std::string preview;
                if (formatIdx <= 0)
                    preview = _T("Same as source");
                else
                {
                    const int format =
                        writable[static_cast<size_t>(formatIdx - 1)];
                    preview = Format::MapFormatToString(format)
                        + FormatCapabilitySuffix(format);
                }
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::BeginCombo("##deblurFormat", preview.c_str()))
                {
                    for (int item = 0; item < itemCount; ++item)
                    {
                        const bool selected = formatIdx == item;
                        std::string label;
                        if (item == 0)
                            label = _T("Same as source");
                        else
                        {
                            const int format = writable[
                                static_cast<size_t>(item - 1)];
                            label = Format::MapFormatToString(format)
                                + FormatCapabilitySuffix(format);
                        }
                        if (ImGui::Selectable(label.c_str(), selected))
                        {
                            imgCtx->deblurFormat = item == 0 ? 0
                                : writable[static_cast<size_t>(item - 1)];
                            formatIdx = item;
                        }
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Directory"));
            ImGui::TableSetColumnIndex(1);
            {
                if (imgCtx->deblurOutDir.empty())
                {
                    imgCtx->deblurOutDir =
                        GetDirectoryFromFilePath(imgCtx->path);
                }
                const float browseWidth = 96.0f;
                char dirBuf[512];
                snprintf(dirBuf, sizeof(dirBuf), "%s",
                    imgCtx->deblurOutDir.c_str());
                ImGui::SetNextItemWidth(
                    -(browseWidth + ImGui::GetStyle().ItemSpacing.x));
                ImGui::InputText("##deblurOutDir", dirBuf, sizeof(dirBuf),
                    ImGuiInputTextFlags_ElideLeft);
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    imgCtx->deblurOutDir = FmtTransTrim(dirBuf);
                }
                ImGui::SameLine();
                if (ImGui::Button(_T("Browse##deblurOutDir"),
                    ImVec2(browseWidth, 0.0f)))
                {
                    char dlgKey[64];
                    snprintf(dlgKey, sizeof(dlgKey), "DeblurDirDlg_%d",
                        imgCtx->imageID);
                    IGFD::FileDialogConfig config;
                    config.path = imgCtx->deblurOutDir.empty()
                        ? "." : imgCtx->deblurOutDir;
                    ImGuiFileDialog::Instance()->OpenDialog(dlgKey,
                        _T("Choose Directory"), nullptr, config);
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output"));
            ImGui::TableSetColumnIndex(1);
            effectiveFormat = imgCtx->deblurFormat != 0
                ? imgCtx->deblurFormat : imgCtx->format;
            outPath = BuildDeblurOutputPath(imgCtx->path,
                imgCtx->deblurOutDir, effectiveFormat);
            ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
            ImGui::TextWrapped("%s", outPath.c_str());
            ImGui::PopStyleColor();

            ImGui::EndTable();
        }
        ImGui::EndDisabled();

        char dlgKey[64];
        snprintf(dlgKey, sizeof(dlgKey), "DeblurDirDlg_%d", imgCtx->imageID);
        if (ImGuiFileDialog::Instance()->IsOpened(dlgKey))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display(dlgKey,
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                std::string dir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
                if (!dir.empty())
                    imgCtx->deblurOutDir = dir;
            }
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::Spacing();

        // ---- Actions / progress ----
        const bool canStart = hasSource && !running && !imgCtx->isLoading &&
            deblurReady;
        if (running)
        {
            DeblurResult progress = imgCtx->deblur.SnapshotResult();
            ImGui::ProgressBar(progress.progress / 100.0f,
                ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));
            ImGui::TextColored(warnColor, "%s",
                progress.phaseKey.empty()
                    ? _T("Deblurring...") : _T(progress.phaseKey.c_str()));
            if (ImGui::Button(_T("Cancel")))
                imgCtx->deblur.Cancel();
        }
        else
        {
            ImGui::BeginDisabled(!canStart);
            if (ImGui::Button(_T("Start Deblur"), ImVec2(200.0f, 0.0f)))
            {
                // Same source-Mat rule as Denoise / Image Trans: an exact
                // output-format match wins, then the decoded image for file
                // formats and the original data for raw formats.
                DeblurSettings settings;
                settings.inputPath = imgCtx->path;
                settings.outputDir = imgCtx->deblurOutDir;
                settings.outputFormat = effectiveFormat;
                settings.mode = imgCtx->deblurMode;

                Image::Mat src;
                if (imgCtx->image.Format() == settings.outputFormat)
                    src = imgCtx->image;
                else if (imgCtx->oriImage.Format() == settings.outputFormat)
                    src = imgCtx->oriImage;
                else if (Format::IsNormalFormat(imgCtx->format))
                    src = imgCtx->image;
                else
                    src = imgCtx->oriImage;
                if (src.Empty())
                {
                    src = imgCtx->image.Empty()
                        ? imgCtx->oriImage : imgCtx->image;
                }

                if (src.Empty())
                {
                    AppNoticeMessage(_T("Failed"),
                        _T("Source image is not available"),
                        ImGuiToastType_Error, 3000);
                }
                else
                {
                    imgCtx->deblurResult = DeblurResult();
                    imgCtx->deblur.Start(settings, src, src.Format());
                    LOGI("Deblur started: %s -> %s\n",
                        imgCtx->path.c_str(), outPath.c_str());
                }
            }
            ImGui::EndDisabled();
            if (!canStart && ImGui::IsItemHovered(
                ImGuiHoveredFlags_AllowWhenDisabled))
            {
                if (!deblurReady)
                    ImGui::SetTooltip("%s",
                        _T("Deblur requires the imagegl plugin"));
                else if (!hasSource)
                    ImGui::SetTooltip("%s",
                        _T("Source image is not available"));
                else if (imgCtx->isLoading)
                    ImGui::SetTooltip("%s", _T("Image is still loading"));
            }
        }

        ImGui::Spacing();

        // ---- Result ----
        ImGui::SeparatorText(_T("Deblur Result"));
        const DeblurResult& result = imgCtx->deblurResult;
        if (running)
        {
            ImGui::TextColored(warnColor, "%s", _T("Deblurring..."));
        }
        else if (result.status == JOB_STATUS_IDLE)
        {
            ImGui::TextColored(mutedColor, "%s", _T("No deblur yet"));
        }
        else if (result.status == JOB_STATUS_SUCCESS)
        {
            ImGui::TextColored(okColor, "%s", _T("Success"));
            if (ImGui::BeginTable("##deblurResult", 2,
                ImGuiTableFlags_SizingFixedFit))
            {
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                    92.0f);
                ImGui::TableSetupColumn("",
                    ImGuiTableColumnFlags_WidthStretch);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Output"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextWrapped("%s", result.outputPath.c_str());

                char sizeBuf[64];
                snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                    result.dstWidth, result.dstHeight);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Size"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(sizeBuf);

                ImGui::EndTable();
            }

            if (ImGui::Button(_T("Copy Path")))
                ImGui::SetClipboardText(result.outputPath.c_str());
            ImGui::SameLine();
            const bool openable = Format::IsNormalFormat(result.dstFormat)
                && FileExists(result.outputPath);
            ImGui::BeginDisabled(!openable);
            if (ImGui::Button(_T("Open Result")))
                OpenImageFile(&appContext, result.outputPath);
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button(_T("Open Folder")))
                FmtTransOpenFolder(
                    GetDirectoryFromFilePath(result.outputPath));
        }
        else if (result.status == JOB_STATUS_CANCELLED)
        {
            ImGui::TextColored(warnColor, "%s", _T("Cancelled"));
        }
        else if (result.status == JOB_STATUS_FAILED)
        {
            ImGui::TextColored(errColor, "%s", _T("Failed"));
            ImGui::TextWrapped("%s", result.errorMessage.empty()
                ? _T("Unknown error") : result.errorMessage.c_str());
            if (ImGui::Button(_T("Copy")))
                ImGui::SetClipboardText(result.errorMessage.c_str());
        }

        ImGui::End();
    }

    static void RenderScaleWindow(ImageContext* imgCtx)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 windowPos = ImVec2(frameSize.x * 0.60f, frameSize.y * 0.10f);
        ImVec2 windowSize = ImVec2(540.0f, 560.0f);
        if (windowPos.x + windowSize.x > frameSize.x)
            windowPos.x = IM_MAX(20.0f, frameSize.x - windowSize.x - 20.0f);
        if (windowPos.y + windowSize.y > frameSize.y)
            windowPos.y = IM_MAX(20.0f, frameSize.y - windowSize.y - 20.0f);
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(480.0f, 480.0f),
            ImVec2(FLT_MAX, FLT_MAX));

        char winBuf[160];
        snprintf(winBuf, sizeof(winBuf), "%s - ImageID %d##scale%d",
            _T("Scale Window"), imgCtx->imageID, imgCtx->imageID);
        if (!ImGui::Begin(winBuf, &imgCtx->scaleOpen))
        {
            ImGui::End();
            return;
        }
        IMGUI_APP_MARKER("Image/Scale");

        const ImVec4 okColor(0.35f, 0.85f, 0.45f, 1.0f);
        const ImVec4 errColor(0.95f, 0.35f, 0.35f, 1.0f);
        const ImVec4 warnColor(1.0f, 0.75f, 0.20f, 1.0f);
        const ImVec4 mutedColor =
            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);

        // ---- Source ----
        ImGui::SeparatorText(_T("Source"));
        if (ImGui::BeginTable("##scaleSrc", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("File"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextWrapped("%s",
                ImageUtils::GetFileName(imgCtx->path).c_str());

            char sizeBuf[64];
            snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                imgCtx->width, imgCtx->height);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Size"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(sizeBuf);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(
                Format::MapFormatToString(imgCtx->format).c_str());

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Channels"));
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%d", imgCtx->channels);

            ImGui::EndTable();
        }

        ImGui::Spacing();

        const bool running = imgCtx->scale.IsRunning();
        const bool hasSource = !imgCtx->image.Empty();
        int effectiveFormat = imgCtx->scaleFormat != 0
            ? imgCtx->scaleFormat : imgCtx->format;
        if (imgCtx->scaleFactorIndex < 0
            || imgCtx->scaleFactorIndex >= kScaleFactorCount)
        {
            imgCtx->scaleFactorIndex = 0;
        }
        std::string outPath = BuildImageScaleOutputPath(imgCtx->path,
            imgCtx->scaleOutDir, effectiveFormat,
            kScaleFactors[imgCtx->scaleFactorIndex].suffix);

        // ---- Settings ----
        ImGui::SeparatorText(_T("Scale Settings"));
        ImGui::BeginDisabled(running);

        if (ImGui::BeginTable("##scaleSettings", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                92.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Factor"));
            ImGui::TableSetColumnIndex(1);
            {
                if (imgCtx->scaleFactorIndex < 0
                    || imgCtx->scaleFactorIndex >= kScaleFactorCount)
                {
                    imgCtx->scaleFactorIndex = 0;
                }
                const char* factorNames[kScaleFactorCount];
                for (int i = 0; i < kScaleFactorCount; ++i)
                    factorNames[i] = kScaleFactors[i].label;
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::Combo("##scaleFactor", &imgCtx->scaleFactorIndex,
                    factorNames, kScaleFactorCount);
            }

            // Anime4K only replaces bicubic on 2x/4x upscales.
            {
                const ScaleFactor& factor =
                    kScaleFactors[imgCtx->scaleFactorIndex];
                const bool upscaleFactor = factor.den == 1 &&
                    (factor.num == 2 || factor.num == 4);
                Plugins::ImagePluginClient& scalePlugin =
                    Plugins::GetImagePluginClient();
                const bool anime4kReady = scalePlugin.Available() &&
                    scalePlugin.HasOp(IVP_OP_SCALE);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Preset"));
                ImGui::TableSetColumnIndex(1);
                int presetIndex = ScalePresetIndex(imgCtx->scalePreset);
                ImGui::BeginDisabled(!upscaleFactor);
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::Combo("##scalePreset", &presetIndex,
                        kScalePresetNames, kScalePresetCount))
                {
                    imgCtx->scalePreset = kScalePresetNames[presetIndex];
                }

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Use GPU (Anime4K)"));
                ImGui::TableSetColumnIndex(1);
                ImGui::Checkbox("##scaleUseGpu", &imgCtx->scaleUseGpu);
                ImGui::EndDisabled();
                if (upscaleFactor && !anime4kReady)
                {
                    ImGui::PushStyleColor(ImGuiCol_Text,
                        ImVec4(1.0f, 0.45f, 0.35f, 1.0f));
                    ImGui::TextUnformatted(_T("Anime4K is not available"));
                    ImGui::PopStyleColor();
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Target Size"));
            ImGui::TableSetColumnIndex(1);
            {
                const ScaleFactor& factor =
                    kScaleFactors[imgCtx->scaleFactorIndex];
                int targetW = 0;
                int targetH = 0;
                if (ComputeScaleTargetSize(imgCtx->width, imgCtx->height,
                    factor.num, factor.den, targetW, targetH))
                {
                    char targetBuf[64];
                    snprintf(targetBuf, sizeof(targetBuf), "%d x %d",
                        targetW, targetH);
                    ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
                    ImGui::TextUnformatted(targetBuf);
                    ImGui::PopStyleColor();
                }
                else
                {
                    ImGui::PushStyleColor(ImGuiCol_Text,
                        ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                    ImGui::TextUnformatted(_T("Output size exceeds the limit"));
                    ImGui::PopStyleColor();
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format Scope"));
            ImGui::TableSetColumnIndex(1);
            RenderFormatScopeCombo("##scaleScope", &imgCtx->scaleScope,
                appContext.writableFormats, imgCtx->scaleFormat, -1.0f);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output Format"));
            ImGui::TableSetColumnIndex(1);
            {
                const std::vector<int>& writable = appContext.writableFormats;
                const std::vector<int> scopeItems = BuildScopeFormatList(
                    writable, imgCtx->scaleScope, imgCtx->scaleFormat);
                const int itemCount = 1 + static_cast<int>(scopeItems.size());
                if (imgCtx->scaleFormat != 0)
                {
                    int found = -1;
                    for (int i = 0; i < (int)scopeItems.size(); ++i)
                    {
                        if (scopeItems[static_cast<size_t>(i)]
                            == imgCtx->scaleFormat)
                        {
                            found = i;
                            break;
                        }
                    }
                    if (found < 0)
                        imgCtx->scaleFormat = 0;
                }
                int formatIdx = 0;
                if (imgCtx->scaleFormat != 0)
                {
                    for (int i = 0; i < (int)scopeItems.size(); ++i)
                    {
                        if (scopeItems[static_cast<size_t>(i)]
                            == imgCtx->scaleFormat)
                        {
                            formatIdx = i + 1;
                            break;
                        }
                    }
                }
                std::string preview;
                if (formatIdx <= 0)
                    preview = _T("Same as source");
                else
                {
                    const int format =
                        scopeItems[static_cast<size_t>(formatIdx - 1)];
                    preview = Format::MapFormatToString(format)
                        + FormatCapabilitySuffix(format);
                }
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::BeginCombo("##scaleFormat", preview.c_str()))
                {
                    for (int item = 0; item < itemCount; ++item)
                    {
                        const bool selected = formatIdx == item;
                        std::string label;
                        if (item == 0)
                            label = _T("Same as source");
                        else
                        {
                            const int format = scopeItems[
                                static_cast<size_t>(item - 1)];
                            label = Format::MapFormatToString(format)
                                + FormatCapabilitySuffix(format);
                        }
                        if (ImGui::Selectable(label.c_str(), selected))
                        {
                            imgCtx->scaleFormat = item == 0
                                ? 0 : scopeItems[static_cast<size_t>(item - 1)];
                            formatIdx = item;
                        }
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Directory"));
            ImGui::TableSetColumnIndex(1);
            {
                if (imgCtx->scaleOutDir.empty())
                {
                    imgCtx->scaleOutDir =
                        GetDirectoryFromFilePath(imgCtx->path);
                }
                const float browseWidth = 96.0f;
                char dirBuf[512];
                snprintf(dirBuf, sizeof(dirBuf), "%s",
                    imgCtx->scaleOutDir.c_str());
                ImGui::SetNextItemWidth(
                    -(browseWidth + ImGui::GetStyle().ItemSpacing.x));
                ImGui::InputText("##scaleOutDir", dirBuf, sizeof(dirBuf),
                    ImGuiInputTextFlags_ElideLeft);
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    imgCtx->scaleOutDir = FmtTransTrim(dirBuf);
                }
                ImGui::SameLine();
                if (ImGui::Button(_T("Browse##scaleOutDir"),
                    ImVec2(browseWidth, 0.0f)))
                {
                    char dlgKey[64];
                    snprintf(dlgKey, sizeof(dlgKey), "ScaleDirDlg_%d",
                        imgCtx->imageID);
                    IGFD::FileDialogConfig config;
                    config.path = imgCtx->scaleOutDir.empty()
                        ? "." : imgCtx->scaleOutDir;
                    ImGuiFileDialog::Instance()->OpenDialog(dlgKey,
                        _T("Choose Directory"), nullptr, config);
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output"));
            ImGui::TableSetColumnIndex(1);
            effectiveFormat = imgCtx->scaleFormat != 0
                ? imgCtx->scaleFormat : imgCtx->format;
            outPath = BuildImageScaleOutputPath(imgCtx->path,
                imgCtx->scaleOutDir, effectiveFormat,
                kScaleFactors[imgCtx->scaleFactorIndex].suffix);
            ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
            ImGui::TextWrapped("%s", outPath.c_str());
            ImGui::PopStyleColor();

            ImGui::EndTable();
        }
        ImGui::EndDisabled();

        char dlgKey[64];
        snprintf(dlgKey, sizeof(dlgKey), "ScaleDirDlg_%d", imgCtx->imageID);
        if (ImGuiFileDialog::Instance()->IsOpened(dlgKey))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display(dlgKey,
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                std::string dir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
                if (!dir.empty())
                    imgCtx->scaleOutDir = dir;
            }
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::Spacing();

        // ---- Actions / progress ----
        const ScaleFactor& activeFactor =
            kScaleFactors[imgCtx->scaleFactorIndex];
        int targetW = 0;
        int targetH = 0;
        const bool sizeOk = ComputeScaleTargetSize(imgCtx->width,
            imgCtx->height, activeFactor.num, activeFactor.den,
            targetW, targetH);
        const bool canStart = hasSource && !running && !imgCtx->isLoading
            && sizeOk;
        if (running)
        {
            ScaleResult progress = imgCtx->scale.SnapshotResult();
            ImGui::ProgressBar(progress.progress / 100.0f,
                ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));
            ImGui::TextColored(warnColor, "%s",
                progress.phaseKey.empty()
                    ? _T("Scaling...") : _T(progress.phaseKey.c_str()));
            if (ImGui::Button(_T("Cancel")))
                imgCtx->scale.Cancel();
        }
        else
        {
            ImGui::BeginDisabled(!canStart);
            if (ImGui::Button(_T("Start Scale"), ImVec2(200.0f, 0.0f)))
            {
                // Pick the source Mat: an exact output-format match wins,
                // then the decoded image for file formats / the original
                // data for raw formats (same rule as Image Trans).
                ScaleSettings settings;
                settings.inputPath = imgCtx->path;
                settings.outputDir = imgCtx->scaleOutDir;
                settings.outputFormat = effectiveFormat;
                settings.outputPath = outPath;
                settings.factorNum = activeFactor.num;
                settings.factorDen = activeFactor.den;
                settings.preset = imgCtx->scalePreset;
                settings.useGpu = imgCtx->scaleUseGpu;

                Image::Mat src;
                if (imgCtx->image.Format() == settings.outputFormat)
                    src = imgCtx->image;
                else if (imgCtx->oriImage.Format() == settings.outputFormat)
                    src = imgCtx->oriImage;
                else if (Format::IsNormalFormat(imgCtx->format))
                    src = imgCtx->image;
                else
                    src = imgCtx->oriImage;
                if (src.Empty())
                {
                    src = imgCtx->image.Empty()
                        ? imgCtx->oriImage : imgCtx->image;
                }

                if (src.Empty())
                {
                    AppNoticeMessage(_T("Failed"),
                        _T("Source image is not available"),
                        ImGuiToastType_Error, 3000);
                }
                else
                {
                    imgCtx->scaleResult = ScaleResult();
                    imgCtx->scale.Start(settings, src, src.Format());
                    LOGI("Scale started: %s -> %s\n",
                        imgCtx->path.c_str(), outPath.c_str());
                }
            }
            ImGui::EndDisabled();
            if (!canStart && ImGui::IsItemHovered(
                ImGuiHoveredFlags_AllowWhenDisabled))
            {
                if (!hasSource)
                    ImGui::SetTooltip("%s",
                        _T("Source image is not available"));
                else if (imgCtx->isLoading)
                    ImGui::SetTooltip("%s", _T("Image is still loading"));
                else if (!sizeOk)
                    ImGui::SetTooltip("%s",
                        _T("Output size exceeds the limit"));
            }
        }

        ImGui::Spacing();

        // ---- Result ----
        ImGui::SeparatorText(_T("Scale Result"));
        const ScaleResult& result = imgCtx->scaleResult;
        if (running)
        {
            ImGui::TextColored(warnColor, "%s", _T("Scaling..."));
        }
        else if (result.status == JOB_STATUS_IDLE)
        {
            ImGui::TextColored(mutedColor, "%s", _T("No scale yet"));
        }
        else if (result.status == JOB_STATUS_SUCCESS)
        {
            ImGui::TextColored(okColor, "%s", _T("Success"));
            if (ImGui::BeginTable("##scaleResult", 2,
                ImGuiTableFlags_SizingFixedFit))
            {
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                    92.0f);
                ImGui::TableSetupColumn("",
                    ImGuiTableColumnFlags_WidthStretch);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Output"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextWrapped("%s", result.outputPath.c_str());

                char sizeBuf[64];
                snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d",
                    result.dstWidth, result.dstHeight);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Size"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(sizeBuf);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Format"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(
                    Format::MapFormatToString(result.dstFormat).c_str());

                ImGui::EndTable();
            }

            if (ImGui::Button(_T("Copy Path")))
                ImGui::SetClipboardText(result.outputPath.c_str());
            ImGui::SameLine();
            const bool openable = Format::IsNormalFormat(result.dstFormat)
                && FileExists(result.outputPath);
            ImGui::BeginDisabled(!openable);
            if (ImGui::Button(_T("Open Result")))
                OpenImageFile(&appContext, result.outputPath);
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button(_T("Open Folder")))
                FmtTransOpenFolder(
                    GetDirectoryFromFilePath(result.outputPath));
        }
        else if (result.status == JOB_STATUS_CANCELLED)
        {
            ImGui::TextColored(warnColor, "%s", _T("Cancelled"));
        }
        else if (result.status == JOB_STATUS_FAILED)
        {
            ImGui::TextColored(errColor, "%s", _T("Failed"));
            ImGui::TextWrapped("%s", result.errorMessage.empty()
                ? _T("Unknown error") : result.errorMessage.c_str());
            if (ImGui::Button(_T("Copy")))
                ImGui::SetClipboardText(result.errorMessage.c_str());
        }

        ImGui::End();
    }

    // ------------------------------------------------------------------------
    // Image info panel: basic file/pixel info + parsed EXIF. Reads only cached
    // data from ImageContext (metadata is parsed on the loader thread), so the
    // UI thread never performs file IO here.
    // ------------------------------------------------------------------------
    static const char* MatDepthName(Image::MatDepth depth)
    {
        switch (depth)
        {
        case Image::CV_8U:  return _T("8-bit");
        case Image::CV_16S: return _T("16-bit int");
        case Image::CV_32S: return _T("32-bit int");
        case Image::CV_32F: return _T("32-bit float");
        case Image::CV_64F: return _T("64-bit float");
        default:            return _T("unknown");
        }
    }

    // Human-readable NCLX transfer function (technical names, not translated).
    static const char* HeifTransferName(int code)
    {
        switch (code)
        {
        case 1:  return "BT.709";
        case 13: return "sRGB";
        case 14: return "BT.2020 (10-bit)";
        case 15: return "BT.2020 (12-bit)";
        case 16: return "PQ (HDR10)";
        case 18: return "HLG";
        default: return nullptr;
        }
    }

    static std::string FormatUnixTime(long long seconds)
    {
        if (seconds <= 0) return std::string();
        std::time_t t = static_cast<std::time_t>(seconds);
        std::tm tmv = {};
#ifdef _WIN32
        localtime_s(&tmv, &t);
#else
        localtime_r(&t, &tmv);
#endif
        char buf[32] = {};
        if (std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv) == 0)
            return std::string();
        return std::string(buf);
    }

    static std::string AspectRatioString(int width, int height)
    {
        if (width <= 0 || height <= 0) return std::string();
        int a = width, b = height;
        while (b != 0)
        {
            const int t = a % b;
            a = b;
            b = t;
        }
        if (a <= 0) return std::string();
        char buf[64] = {};
        snprintf(buf, sizeof(buf), "%d:%d", width / a, height / a);
        return std::string(buf);
    }

    // Renders "label: value" only when value is non-empty. Returns true if a
    // row was drawn, so the caller can detect "no EXIF data".
    static bool InfoRow(const char* label, const std::string& value)
    {
        if (value.empty()) return false;
        ImGui::Text("%s: %s", _T(label), value.c_str());
        return true;
    }

    static void RenderImageInfoWindow(ImageContext* imgCtx)
    {
        char windowTile[256] = {};
        {
            char display[128];
            sprintf(display, _T("ImageID %d Info"), imgCtx->imageID);
            snprintf(windowTile, sizeof(windowTile), "%s##imgInfo", display);
        }

        if (!ImGui::Begin(windowTile, &imgCtx->infoWindowOpen))
        {
            ImGui::End();
            return;
        }

        if (imgCtx->isLoading)
        {
            ImGui::TextUnformatted(_T("Loading..."));
            ImGui::End();
            return;
        }

        // ---- Basic info ---------------------------------------------------
        ImGui::TextUnformatted(_T("Basic"));
        ImGui::Separator();

        std::string fileName = imgCtx->path;
        const std::size_t slash = fileName.find_last_of("/\\");
        if (slash != std::string::npos)
            fileName = fileName.substr(slash + 1);
        InfoRow("File name", fileName);
        InfoRow("Full path", imgCtx->path);

        std::string ext;
        const std::size_t dot = fileName.find_last_of('.');
        if (dot != std::string::npos && dot + 1 < fileName.size())
            ext = fileName.substr(dot + 1);
        for (char& c : ext)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        InfoRow("Extension", ext);

        InfoRow("Format", Format::MapFormatToString(imgCtx->format));

        if (imgCtx->width > 0 && imgCtx->height > 0)
        {
            char buf[64] = {};
            snprintf(buf, sizeof(buf), "%d x %d", imgCtx->width, imgCtx->height);
            InfoRow("Pixel size", buf);
        }

        const int channels = !imgCtx->oriImage.Empty()
            ? imgCtx->oriImage.Channels() : imgCtx->channels;
        if (channels > 0)
            InfoRow("Channels", std::to_string(channels));
        if (!imgCtx->oriImage.Empty())
            InfoRow("Pixel depth",
                MatDepthName(static_cast<Image::MatDepth>(imgCtx->oriImage.Depth())));
        if (imgCtx->hbd.bitDepth > 8)
        {
            char bd[32] = {};
            snprintf(bd, sizeof(bd), "%d-bit", imgCtx->hbd.bitDepth);
            InfoRow("Bit depth", bd);
            const char* tf = HeifTransferName(imgCtx->hbdColor.transferCode);
            if (tf != nullptr)
                InfoRow("Transfer", tf);
        }
        InfoRow("Aspect ratio", AspectRatioString(imgCtx->width, imgCtx->height));

        if (!imgCtx->image.Empty())
        {
            const long long decoded =
                static_cast<long long>(imgCtx->image.Cols()) *
                static_cast<long long>(imgCtx->image.Rows()) *
                static_cast<long long>(imgCtx->image.ElemSize());
            InfoRow("Decoded size", FmtTransFormatBytes(decoded));
        }
        if (imgCtx->fileSize > 0)
            InfoRow("File size",
                FmtTransFormatBytes(static_cast<long long>(imgCtx->fileSize)));
        InfoRow("Modified", FormatUnixTime(imgCtx->fileMtime));

        // ---- EXIF ---------------------------------------------------------
        ImGui::Spacing();
        ImGui::TextUnformatted(_T("EXIF"));
        ImGui::Separator();

        const Image::ImageMetadata& meta = imgCtx->metadata;
        bool any = false;
        char buf[128] = {};

        any |= InfoRow("Camera make", meta.make);
        any |= InfoRow("Camera model", meta.model);
        any |= InfoRow("Lens", meta.lens);
        any |= InfoRow("Software", meta.software);
        any |= InfoRow("Artist", meta.artist);
        any |= InfoRow("Description", meta.description);
        any |= InfoRow("Date taken", meta.dateTimeOriginal);
        any |= InfoRow("Exposure time", meta.exposureTime);

        if (meta.fNumber > 0.0)
        {
            snprintf(buf, sizeof(buf), "f/%.1f", meta.fNumber);
            any |= InfoRow("Aperture", buf);
        }
        if (meta.isoSpeed > 0)
        {
            any |= InfoRow("ISO", std::to_string(meta.isoSpeed));
        }
        if (meta.focalLength > 0.0)
        {
            snprintf(buf, sizeof(buf), "%.1f mm", meta.focalLength);
            any |= InfoRow("Focal length", buf);
        }
        if (meta.focalLength35 > 0.0)
        {
            snprintf(buf, sizeof(buf), "%.0f mm", meta.focalLength35);
            any |= InfoRow("35mm equivalent", buf);
        }
        if (meta.orientation > 0)
        {
            any |= InfoRow("Orientation", std::to_string(meta.orientation));
        }
        any |= InfoRow("Color space", meta.colorSpace);
        any |= InfoRow("Comment", meta.comment);

        if (meta.gps.valid)
        {
            snprintf(buf, sizeof(buf), "%.6f, %.6f",
                meta.gps.latitude, meta.gps.longitude);
            any |= InfoRow("GPS", buf);
            if (meta.gps.hasAltitude)
            {
                snprintf(buf, sizeof(buf), "%.1f m", meta.gps.altitude);
                any |= InfoRow("Altitude", buf);
            }
        }

        if (!any)
            ImGui::TextUnformatted(_T("No EXIF data"));

        ImGui::End();
    }

    // Switch the visible native frame. Frames inside the 3-frame window are
    // swapped from the cache; a target outside it queues a fresh window load.
    // The zoom/pan state is intentionally left untouched.
    static void RequestFrame(ImageContext* imgCtx, int target)
    {
        if (!imgCtx || imgCtx->frameCount <= 1)
            return;
        if (target < 0)
            target = 0;
        if (target >= imgCtx->frameCount)
            target = imgCtx->frameCount - 1;
        if (target == imgCtx->currentFrame && imgCtx->hasImageLoaded &&
            imgCtx->frameBatchStart >= 0)
        {
            return;
        }

        imgCtx->currentFrame = target;
        const int offset = target - imgCtx->frameBatchStart;
        if (imgCtx->frameBatchStart >= 0 && offset >= 0 &&
            offset < static_cast<int>(imgCtx->frameCache.size()))
        {
            const FrameSlot& slot = imgCtx->frameCache[offset];
            imgCtx->image = slot.image;
            imgCtx->oriImage = slot.oriImage;
            imgCtx->hasImageLoaded = true;
            imgCtx->textureId = GLTexture::UploadImage(imgCtx->image,
                imgCtx->textureId, &imgCtx->grayPixelBuffer, &imgCtx->dataPtr);
            return;
        }

        // Out of the cached window: clear the displayed frame and let
        // LoadImageData dispatch a new 3-frame batch centered on the target.
        imgCtx->pendingFrame = target;
        imgCtx->hasImageLoaded = false;
        imgCtx->image = Image::Mat();
        imgCtx->oriImage = Image::Mat();
        imgCtx->frameCache.clear();
        imgCtx->frameBatchStart = -1;
        if (imgCtx->isLoading)
            imgCtx->cancelLoad = true;
    }

    // Floating frame controls drawn inside the zoomable image's child region
    // (via the Zoomable overlay hook), horizontally centered at the bottom of
    // the image. Returning true suppresses zoom/pan while hovering the bar.
    static bool DrawFrameOverlay(void* userData)
    {
        ImageContext* imgCtx = static_cast<ImageContext*>(userData);
        if (!imgCtx || imgCtx->frameCount <= 1)
            return false;

        const ImGuiStyle& style = ImGui::GetStyle();
        const char* prevLabel = _T("Prev Frame");
        const char* nextLabel = _T("Next Frame");
        char info[64];
        snprintf(info, sizeof(info), _T("Frame %d / %d"),
            imgCtx->currentFrame + 1, imgCtx->frameCount);

        const float groupWidth =
            ImGui::CalcTextSize(prevLabel).x + style.FramePadding.x * 2.0f +
            style.ItemSpacing.x +
            ImGui::CalcTextSize(nextLabel).x + style.FramePadding.x * 2.0f +
            style.ItemSpacing.x +
            ImGui::CalcTextSize(info).x;

        // The current window is Zoomable's "ImageRegion" child: place the bar
        // near its bottom edge and center it on the available width.
        const ImVec2 winPos = ImGui::GetWindowPos();
        const ImVec2 winSize = ImGui::GetWindowSize();
        float x = winPos.x + (winSize.x - groupWidth) * 0.5f;
        if (x < winPos.x + style.WindowPadding.x)
            x = winPos.x + style.WindowPadding.x;
        const float y = winPos.y + winSize.y - style.WindowPadding.y -
            ImGui::GetFrameHeight();

        // Translucent backing keeps the controls readable over any image.
        const ImVec2 rectMin(x - style.FramePadding.x,
            y - style.FramePadding.y);
        const ImVec2 rectMax(x + groupWidth + style.FramePadding.x,
            y + ImGui::GetFrameHeight() + style.FramePadding.y);
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        drawList->AddRectFilled(rectMin, rectMax,
            IM_COL32(0, 0, 0, 120), style.FrameRounding);

        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::BeginGroup();
        const int lastFrame = imgCtx->frameCount - 1;
        ImGui::BeginDisabled(imgCtx->currentFrame <= 0);
        if (ImGui::Button(prevLabel))
            RequestFrame(imgCtx, imgCtx->currentFrame - 1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(imgCtx->currentFrame >= lastFrame);
        if (ImGui::Button(nextLabel))
            RequestFrame(imgCtx, imgCtx->currentFrame + 1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextUnformatted(info);
        ImGui::EndGroup();
        // Groups do not take part in hover-id tracking, so test the bar's
        // screen rect directly to suppress zoom/pan over the controls.
        return ImGui::IsMouseHoveringRect(rectMin, rectMax);
    }

    static void RenderImageWindow(ImageContext* imgCtx)
    {
        // Finalize a completed denoise job even when its panel is closed.
        DenoiseResult denoiseDone;
        if (imgCtx->denoise.Poll(denoiseDone))
        {
            imgCtx->denoiseResult = denoiseDone;
            char msg[600];
            if (denoiseDone.status == JOB_STATUS_SUCCESS)
            {
                snprintf(msg, sizeof(msg), _T("Denoised to: %s"),
                    denoiseDone.outputPath.c_str());
                AppNoticeMessage(_T("Success"), msg,
                    ImGuiToastType_Success, 3000);
            }
            else if (denoiseDone.status == JOB_STATUS_CANCELLED)
            {
                AppNoticeMessage(_T("Cancelled"),
                    _T("Denoise cancelled"),
                    ImGuiToastType_Info, 2000);
            }
            else if (denoiseDone.status == JOB_STATUS_FAILED)
            {
                snprintf(msg, sizeof(msg), _T("Denoise failed: %s"),
                    denoiseDone.errorMessage.empty()
                        ? _T("Unknown error")
                        : denoiseDone.errorMessage.c_str());
                AppNoticeMessage(_T("Failed"), msg,
                    ImGuiToastType_Error, 5000);
            }
        }

        // Finalize a completed scale job even when its panel is closed.
        ScaleResult scaleDone;
        if (imgCtx->scale.Poll(scaleDone))
        {
            imgCtx->scaleResult = scaleDone;
            char msg[600];
            if (scaleDone.status == JOB_STATUS_SUCCESS)
            {
                snprintf(msg, sizeof(msg), _T("Scaled to: %s"),
                    scaleDone.outputPath.c_str());
                AppNoticeMessage(_T("Success"), msg,
                    ImGuiToastType_Success, 3000);
            }
            else if (scaleDone.status == JOB_STATUS_CANCELLED)
            {
                AppNoticeMessage(_T("Cancelled"),
                    _T("Scale cancelled"),
                    ImGuiToastType_Info, 2000);
            }
            else if (scaleDone.status == JOB_STATUS_FAILED)
            {
                snprintf(msg, sizeof(msg), _T("Scale failed: %s"),
                    scaleDone.errorMessage.empty()
                        ? _T("Unknown error")
                        : scaleDone.errorMessage.c_str());
                AppNoticeMessage(_T("Failed"), msg,
                    ImGuiToastType_Error, 5000);
            }
        }

        // Finalize a completed "Image Trans" job even when its window is
        // closed, so the user still gets a notification.
        if (PollFmtTrans(imgCtx))
        {
            const FmtTransResult& result = imgCtx->fmtTransResult;
            char msg[600];
            if (result.success)
            {
                snprintf(msg, sizeof(msg), _T("Converted to: %s"),
                    result.outPath.c_str());
                AppNoticeMessage(_T("Success"), msg,
                    ImGuiToastType_Success, 3000);
                LOGI("Image Trans (%dx%d) -> %s\n",
                    result.outWidth, result.outHeight,
                    result.outPath.c_str());
            }
            else if (result.cancelled)
            {
                AppNoticeMessage(_T("Cancelled"),
                    _T("Conversion cancelled"),
                    ImGuiToastType_Info, 2000);
                LOGI("Image Trans cancelled: %s\n",
                    result.outPath.c_str());
            }
            else
            {
                snprintf(msg, sizeof(msg), _T("Convert failed: %s"),
                    result.error.empty()
                        ? _T("Unknown error") : result.error.c_str());
                AppNoticeMessage(_T("Failed"), msg,
                    ImGuiToastType_Error, 5000);
                LOGI("Image Trans failed: %s\n", result.error.c_str());
            }
        }

        GLuint textureId = 0;

        if (LoadImageData(imgCtx))
        {
            // Image already loaded (synchronous path for first frame after async completes)
            textureId = imgCtx->textureId;
        }
        else if (imgCtx->isLoading)
        {
            // Async load in progress — show default while waiting
            imgCtx->demoTextureId = GLTexture::UploadDefault(
                imgCtx->demoTextureId, &imgCtx->dataPtr);
            textureId = imgCtx->demoTextureId;
        }
        else
        {
            // Load failed or no path — show default
            imgCtx->demoTextureId = GLTexture::UploadDefault(
                imgCtx->demoTextureId, &imgCtx->dataPtr);
            textureId = imgCtx->demoTextureId;
        }

        unsigned char* dataPtr = imgCtx->dataPtr;
        const size_t width = imgCtx->width, height = imgCtx->height, channels = imgCtx->channels;
        // Our state
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        ImGuiImage::State& zoomState = imgCtx->zoomState;
        zoomState.textureSize = ImVec2(width, height);

        ImVec2 displaySize{ 0, 0 };
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2& imageWindowPos = imgCtx->initialPos;
        ImVec2& imageWindowSize = imgCtx->initialSize;
        // ---- Window flags (maximized = no decorations) ----
        ImGuiWindowFlags windowFlags = ImGuiWindowFlags_MenuBar;
        if (imgCtx->isMaximized)
            windowFlags |= ImGuiWindowFlags_NoTitleBar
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
            char display[256];
            char frameSuffix[48] = "";
            if (imgCtx->frameCount > 1)
            {
                snprintf(frameSuffix, sizeof(frameSuffix), " [%d/%d]",
                    imgCtx->currentFrame + 1, imgCtx->frameCount);
            }
            sprintf(display, _T("Image ID %d :%s%s%s"),
                imgCtx->imageID,
                imgCtx->path.c_str(),
                frameSuffix,
                imgCtx->isLoading ? _T(" [Loading...]") : "");
            snprintf(winTitle, sizeof(winTitle), "%s##imgViewer%d", display, imgCtx->imageID);
        }
        if (ImGui::Begin(winTitle, &imgCtx->imgWindowOpen, windowFlags))
        {
            IMGUI_APP_MARKER("Image");

            if (!g_manualSettingsPrompts.empty() &&
                g_manualSettingsPrompts.front() == imgCtx)
            {
                RenderManualSettingsPrompt();
            }

            // Capture the real window geometry before any menu popup is
            // opened. Inside a popup GetWindowPos/GetWindowSize would return
            // the popup's geometry, which is tiny and would corrupt the
            // saved size used to restore the window after maximizing.
            const ImVec2 windowPos = ImGui::GetWindowPos();
            const ImVec2 windowSize = ImGui::GetWindowSize();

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
                    imgCtx->savedPos = windowPos;
                    imgCtx->savedSize = windowSize;
                    imgCtx->isMaximized = true;
                }
            }
            //ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8, 16));
            // ---- Menu bar (hidden when maximized) ----
            if (ImGui::BeginMenuBar())
            {
                if (ImGui::BeginMenu(_T("View")))
                {
                    IMGUI_APP_MARKER("Menu/View");
                    ImGui::MenuItem(_T("CtrlPanel"), "", &imgCtx->ctrlWindowOpen);
                    ImGui::MenuItem(_T("HexPanel"), "", &imgCtx->hexWindowOpen);
                    ImGui::MenuItem(_T("InfoPanel"), "", &imgCtx->infoWindowOpen);
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(_T("Window")))
                {
                    IMGUI_APP_MARKER("Menu/Window");
                    if (ImGui::MenuItem(_T("MaxView"), _T("F11"), &imgCtx->isMaximized))
                    {
                        if (imgCtx->isMaximized)
                        {
                            imgCtx->savedPos = windowPos;
                            imgCtx->savedSize = windowSize;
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
                    ImGui::MenuItem(_T("Denoise"), "", &imgCtx->denoiseOpen);
                    ImGui::MenuItem(_T("Deblur..."), "", &imgCtx->deblurOpen);
                    ImGui::MenuItem(_T("Scale"), "", &imgCtx->scaleOpen);
                    ImGui::MenuItem(_T("Rotate..."), "", &imgCtx->rotateOpen);
                    ImGui::MenuItem(_T("Split Frames..."), "", &imgCtx->splitOpen);
                    ImGui::EndMenu();
                }
                RenderImageSettingMenu(imgCtx);
                ImGui::EndMenuBar();
            }
            //ImGui::PopStyleVar();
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
                if (imgCtx->frameCount > 1)
                {
                    // The overlay is drawn inside the zoomable image's child
                    // so the controls float at the bottom center of the image.
                    ImGuiImage::Zoomable(textureId, displaySize, &zoomState,
                        &DrawFrameOverlay, imgCtx);
                }
                else
                {
                    ImGuiImage::Zoomable(textureId, displaySize, &zoomState);
                }
                if (imgCtx->frameCount > 1 &&
                    !ImGui::GetIO().WantTextInput &&
                    ImGui::IsWindowFocused(
                        ImGuiFocusedFlags_RootAndChildWindows))
                {
                    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
                        RequestFrame(imgCtx, imgCtx->currentFrame - 1);
                    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
                        RequestFrame(imgCtx, imgCtx->currentFrame + 1);
                }
                // The inspector reads the zoom/pan adjusted pixel from the
                // widget state (top-left origin, pixel units) instead of
                // re-deriving UV from the display rect, which ignored zoom.
                const ImVec2 mousePos = zoomState.mousePosition;
                // mousePosition is clamped to the texture, so hovering the
                // letterbox bars would otherwise inspect the nearest edge
                // pixel. Require the pointer to be over the drawn image itself.
                const bool mouseOnImage = zoomState.mouseInsideImage &&
                    mousePos.x >= 0.0f && mousePos.x <= (float)width &&
                    mousePos.y >= 0.0f && mousePos.y <= (float)height;
                if (io.KeyShift && io.MouseDown[0] && mouseOnImage &&
                    imgCtx->hasImageLoaded && !imgCtx->image.Empty() &&
                    dataPtr != nullptr)
                {
                    ImageInspect::inspect((int)width, (int)height, (int)channels,
                        dataPtr, mousePos);
                }
            }
        }
        ImGui::End();
        if (imgCtx->ctrlWindowOpen)
        {
            //ImVec2 frameSize = ImGui::GetMainViewport()->Size;
            // Position controls panel to the right of the image window, using
            // the same cascade offset so they stay together.
            ImVec2 controlsWindowPos = ImVec2(
                imgCtx->initialPos.x,
                imgCtx->initialPos.y + imgCtx->initialSize.y + 30);
            ImVec2 controlsWindowSize = ImVec2(frameSize.x * 0.4f, frameSize.y * 0.2f);
            ImGui::SetNextWindowPos(controlsWindowPos, ImGuiCond_Appearing);
            ImGui::SetNextWindowSize(controlsWindowSize, ImGuiCond_Appearing);
            {
                char windowTile[256] = {};
                {
                    char display[128];
                    sprintf(display, _T("ImageID %d Controls"), imgCtx->imageID);
                    snprintf(windowTile, sizeof(windowTile), "%s##imgCtrls", display);
                }
                ImGui::Begin(windowTile, &imgCtx->ctrlWindowOpen);
                ImGui::SameLine();
                ImGui::Checkbox(_T("Enable Zoom/Pan"), &zoomState.zoomPanEnabled);
                ImGui::SameLine();
                ImGui::Checkbox(_T("Maintain Aspect Ratio"), &zoomState.maintainAspectRatio);
                ImGui::SameLine();
                if (ImGui::Button(_T("Reset Zoom/Pan")))
                {
                    zoomState.zoomLevel = 1.0f;
                    zoomState.panOffset = ImVec2(0.0f, 0.0f);
                }
                ImGui::Separator();
                ImGui::Text(_T("Texture Size: %zu x %zu"), width, height);
                ImGui::SameLine();
                ImGui::Text(_T("Display Size: %.0f x %.0f"), zoomState.displaySize.x, zoomState.displaySize.y);
                ImGui::SameLine();
                ImGui::Text(_T("Zoom Level: %.2f%%"), zoomState.zoomLevel * 100.0f);
                ImGui::Separator();
                ImGui::Text(_T("Pan Offset: (%.2f, %.2f)"), zoomState.panOffset.x * width,
                    zoomState.panOffset.y * height);
                ImGui::SameLine();
                ImGui::Text(_T("Mouse Pos: (%.2f, %.2f)"), zoomState.mousePosition.x,
                    zoomState.mousePosition.y);
                ImGui::End();
            }
        }
        if (imgCtx->hexWindowOpen)
        {
            static MemoryEditor memEditor;
            char windowTile[256] = {};
            {
                char display[128];
                sprintf(display, _T("ImageID %d Memory Editor"), imgCtx->imageID);
                snprintf(windowTile, sizeof(windowTile), "%s##imgMemEd", display);
            }
            // Only inspect the decoded image. While loading or after a failed
            // load dataPtr points at the 320x240 checkerboard, which does not
            // match width/height, so using it would read out of bounds.
            if (!imgCtx->image.Empty() && dataPtr != nullptr)
            {
                size_t dataSize = width * height * channels;
                memEditor.DrawWindow(windowTile, dataPtr, dataSize);
                // DrawWindow's own close button only clears its internal flag;
                // mirror it so the window hides and the View menu unchecks.
                imgCtx->hexWindowOpen = memEditor.Open;
            }
            else
            {
                // No decoded data yet: still show a window so it stays closeable.
                if (ImGui::Begin(windowTile, &imgCtx->hexWindowOpen))
                    ImGui::TextUnformatted(_T("No image data"));
                ImGui::End();
            }
        }
        if (imgCtx->formatTransOpen) {
            RenderFmtTransSettingWindow(imgCtx);
        }
        if (imgCtx->denoiseOpen) {
            RenderDenoiseWindow(imgCtx);
        }
        if (imgCtx->deblurOpen) {
            RenderDeblurWindow(imgCtx);
        }
        if (imgCtx->scaleOpen) {
            RenderScaleWindow(imgCtx);
        }
        if (imgCtx->rotateOpen) {
            RenderRotateWindow(imgCtx);
        }
        if (imgCtx->splitOpen) {
            RenderSplitWindow(imgCtx);
        }
        if (imgCtx->infoWindowOpen) {
            RenderImageInfoWindow(imgCtx);
        }

    }

#ifndef NDEBUG
    // (one file path per line; lines starting with '#' are skipped)
    // ========================================================================
    static void LoadFilesFromFileList()
    {
        std::ifstream file("openFiles.txt");
        if (!file.is_open())
            return; // no file list — proceed normally

        LOGI("[debug] loading openFiles.txt\n");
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

    void Initialize()
    {
        // Initialize translation system (detect system language)
        i18n::Init();

        // Discover and start the out-of-process image plugin (optional).
        Plugins::GetImagePluginClient().Initialize();

        // Perf monitoring: honor PERF_STAT / PERF_TRACE env vars, then sync
        // menu toggles with the resulting state.
        ImageUtils::PerfInitFromEnv();
        appContext.perfStats = ImageUtils::PerfIsEnabled() != 0;
        appContext.perfTraceRec = ImageUtils::PerfTraceIsActive() != 0;

        ImGuiIO* io = &ImGui::GetIO();
        // Persist the window layout with the other user settings instead of the
        // default CWD-relative "imgui.ini" (which is unwritable when launched
        // from Finder, where CWD is "/").
        static const std::string iniPath = Platform::ConfigPath("imgui.ini");
        io->IniFilename = iniPath.c_str();
        // We must load a font before loading notify, because we cannot merge font-awesome with default font
        // FontDataOwnedByAtlas = false is required (also in ImGui::MergeIconsWithLatestFont())
        // because otherwise ImGui will call free() while freeing resources which will lead into a crash
        // since tahoma is defined as readonly and wasn't allocated with malloc()
        ImFontConfig font_cfg;
        font_cfg.FontDataOwnedByAtlas = false;
        io->Fonts->AddFontFromMemoryTTF((void*)tahoma, sizeof(tahoma), DEFAULT_FONT_SIZE, &font_cfg);

        // Merge CJK font for Chinese UI (try system fonts first)
        {
            ImFontConfig cjkCfg;
            cjkCfg.MergeMode = true;
            cjkCfg.FontDataOwnedByAtlas = false;
            // Build glyph ranges for CJK (Simplified Chinese)
            static const ImWchar cjkRanges[] = {
                0x0020, 0x00FF,   // Basic Latin + Latin Supplement
                0x2000, 0x206F,   // General Punctuation
                0x3000, 0x30FF,   // CJK Symbols and Punctuation, Hiragana, Katakana
                0x4E00, 0x9FFF,   // CJK Unified Ideographs (common)
                0xFF00, 0xFFEF,   // Halfwidth and Fullwidth Forms
                0,
            };
            bool cjkLoaded = false;
            const char* cjkFontPaths[] = {
#ifdef _WIN32
                "C:\\Windows\\Fonts\\msyh.ttc",
                "C:\\Windows\\Fonts\\simhei.ttf",
                "C:\\Windows\\Fonts\\simsun.ttc",
#elif defined(__APPLE__)
                // PingFang ships on every modern macOS; the others are fallbacks.
                "/System/Library/Fonts/PingFang.ttc",
                "/System/Library/Fonts/Hiragino Sans GB.ttc",
                "/Library/Fonts/Arial Unicode.ttf",
#else
                "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
                "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
                "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
#endif
                nullptr
            };
            for (int i = 0; cjkFontPaths[i] && !cjkLoaded; ++i) {
                FILE* f = fopen(cjkFontPaths[i], "rb");
                if (f) { fclose(f); cjkLoaded = true; }
                if (cjkLoaded)
                    io->Fonts->AddFontFromFileTTF(cjkFontPaths[i], DEFAULT_FONT_SIZE, &cjkCfg, cjkRanges);
            }
            if (!cjkLoaded) {
                LOGW("CJK font not found; Chinese text may display as boxes");
            }
        }

        // Initialize notify
        ImGui::MergeIconsWithLatestFont(16.f, false);
        appContext.showFontSize = DEFAULT_FONT_SIZE;
        LoadConfig(&appContext);
        ApplyTheme(appContext.theme);

        appContext.imageBits.reset();
        memset(appContext.imageContext, 0, sizeof(appContext.imageContext));
        appContext.supportedFormats.reserve(256);
        appContext.supportedFormats = Format::QueryReadableFormats();
        appContext.writableFormats = Format::QueryWritableFormats();
        // NOTE: debug batch open (openFiles.txt) is deferred to the first
        // rendered frame — see RenderUi(). Opening here would size windows
        // from a not-yet-initialized (0,0) main viewport.
        SetLogOutputMode(LOG_OUTPUT_NONE);
    }

    AppStatus RenderUi()
    {
#ifndef NDEBUG
        // openFiles.txt batch open must run inside a frame: OpenImageFile
        // derives window geometry from the main viewport, which is (0,0)
        // before the first ImGui::NewFrame() and would yield zero-sized
        // windows that never expand.
        static bool sOpenedFileList = false;
        if (!sOpenedFileList) { sOpenedFileList = true; LoadFilesFromFileList(); }
#endif
        // Finalize any completed async image loads before rendering
        for (const auto& failure : PollAsyncLoads(&appContext))
        {
            char errBuf[512];
            snprintf(errBuf, sizeof(errBuf), _T("Load failed: %s"),
                failure.errorMessage.c_str());
            AppNoticeMessage(_T("Load Failed"), errBuf,
                ImGuiToastType_Error, 500);
        }

        RenderWindowMenuBar(&appContext);

        if (appContext.showAbout) { RenderAboutWindow(&appContext.showAbout); }
        if (appContext.showPerf) { RenderPerfWindow(&appContext.showPerf); }
        if (appContext.showAppColorPicker) { RenderColorPicker(&appContext.showAppColorPicker); }

        if (appContext.currentMode == MODE_BATCH_FMTTRANS)
        {
            // ---- Batch Convert Mode ----
            if (!appContext.batchContext)
                appContext.batchContext = CreateBatchContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderBatchConvertWindow(appContext.batchContext);
        }
        else if (appContext.currentMode == MODE_BATCH_SCALE)
        {
            // ---- Batch Scale Mode ----
            if (!appContext.batchScaleContext)
                appContext.batchScaleContext = CreateBatchScaleContext(
                    appContext.supportedFormats);
            RenderBatchScaleWindow(appContext.batchScaleContext);
        }
        else if (appContext.currentMode == MODE_BATCH_POST)
        {
            // ---- Batch Post-process Mode (plugin POSTPROCESS op) ----
            if (!appContext.batchPostContext)
                appContext.batchPostContext = CreateBatchPostContext(
                    appContext.supportedFormats);
            RenderBatchPostWindow(appContext.batchPostContext);
        }
        else if (appContext.currentMode == MODE_BATCH_RENAME)
        {
            // ---- Batch Rename Mode ----
            if (!appContext.batchRenameContext)
            {
                const std::string lastDir =
                    GetDirectoryFromFilePath(appContext.openPath);
                appContext.batchRenameContext = CreateBatchRenameContext(
                    appContext.supportedFormats,
                    IsDirectoryPath(lastDir) ? lastDir : std::string());
            }
            RenderBatchRenameWindow(appContext.batchRenameContext,
                &appContext);
        }
        else if (appContext.currentMode == MODE_SUPER_RES)
        {
            if (!appContext.superResContext)
                appContext.superResContext = CreateSuperResContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderSuperResWindow(appContext.superResContext);
        }
        else if (appContext.currentMode == MODE_RESTORE)
        {
            if (!appContext.restoreContext)
                appContext.restoreContext = CreateRestoreContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderRestoreWindow(appContext.restoreContext);
        }
        else if (appContext.currentMode == MODE_BATCH_WATERMARK)
        {
            // ---- Batch Watermark Mode (plugin or CPU fallback) ----
            if (!appContext.batchWatermarkContext)
            {
                const std::string lastDir =
                    GetDirectoryFromFilePath(appContext.openPath);
                appContext.batchWatermarkContext =
                    CreateBatchWatermarkContext(appContext.supportedFormats,
                        appContext.writableFormats,
                        IsDirectoryPath(lastDir) ? lastDir : std::string());
            }
            RenderBatchWatermarkWindow(appContext.batchWatermarkContext);
        }
        else if (appContext.currentMode == MODE_SDR2HDR)
        {
            if (!appContext.sdr2hdrContext)
                appContext.sdr2hdrContext = CreateSdr2HdrContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderSdr2HdrWindow(appContext.sdr2hdrContext);
        }
        else if (appContext.currentMode == MODE_HDR2SDR)
        {
            if (!appContext.hdr2sdrContext)
                appContext.hdr2sdrContext = CreateHdr2SdrContext(
                    appContext.supportedFormats, appContext.writableFormats);
            RenderHdr2SdrWindow(appContext.hdr2sdrContext);
        }
        else if(appContext.currentMode == MODE_COMPARE)
        {
            OpenCompareWindow(&appContext);
            RenderCompareWindow(&appContext);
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
                        DestroyFmtTrans(imgCtx);
                        imgCtx->frameCache.clear();
                        GLTexture::Delete(imgCtx->textureId);
                        GLTexture::Delete(imgCtx->demoTextureId);
                        appContext.imageContext[i] = NULL;
                        appContext.imageBits.set(i, false);
                        RemoveManualSettingsPrompt(imgCtx);
                        delete imgCtx;
                    }
                }
            }
        }

        // Toasts must be rendered every frame so their lifetime can expire.
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 5.f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(43.f / 255.f, 43.f / 255.f, 43.f / 255.f, 100.f / 255.f));
        ImGui::RenderNotifications();
        ImGui::PopStyleVar(1);
        ImGui::PopStyleColor(1);

        return appContext.appStatus;
    }
    void CleanUp()
    {
        // Persist settings (theme + recent files) to appConfig.txt,
        // then drop the legacy recentFiles.txt if it still exists.
        SaveConfig(&appContext);

        // Stop the compare worker first — it holds its own Mat snapshots
        // (shared pixel data), so joining before the image windows are
        // reaped below is safe either way. Also frees its GL textures.
        CloseCompareWindow(&appContext);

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
                // Join the conversion worker before the context is freed.
                DestroyFmtTrans(imgCtx);
                imgCtx->frameCache.clear();
                GLTexture::Delete(imgCtx->textureId);
                GLTexture::Delete(imgCtx->demoTextureId);
                appContext.imageContext[i] = NULL;
                appContext.imageBits.set(i, false);
                RemoveManualSettingsPrompt(imgCtx);
                delete imgCtx;
            }
        }
        DestroyBatchContext(appContext.batchContext);
        DestroyBatchScaleContext(appContext.batchScaleContext);
        DestroyBatchPostContext(appContext.batchPostContext);
        DestroyBatchRenameContext(appContext.batchRenameContext);
        DestroyBatchWatermarkContext(appContext.batchWatermarkContext);
        DestroySuperResContext(appContext.superResContext);
        DestroyRestoreContext(appContext.restoreContext);
        DestroySdr2HdrContext(appContext.sdr2hdrContext);
        DestroyHdr2SdrContext(appContext.hdr2sdrContext);
        // Join the perf poller before the client tears the sandboxes down: it
        // may be blocked inside a query.
        g_pluginPerfPanel.Stop();
        Plugins::GetImagePluginClient().Shutdown();
    }
}; //namespace
#endif