#include "app_common.h"
#include "app_config.h"
#include "app_fs.h"
#include "app_ui_common.h"
#include "image_settings.h"
#include "viewer_session.h"

namespace Application
{
    template <std::size_t N>
    int findFirstZeroBit(const std::bitset<N>& bits) {
        for (std::size_t i = 0; i < N; ++i) {
            if (!bits.test(i)) {    // test(i) returns true if bit i is set
                return static_cast<int>(i);
            }
        }
        return -1;   // all bits are set
    }

    void OpenImageFile(AppContext* appCtx, const std::string& filePath)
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
                    OpenImageFile(&GetAppContext(), img);
            }
            else if (FileExists(path))
            {
                OpenImageFile(&GetAppContext(), path);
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
        if (GetAppContext().currentMode == MODE_COMPARE)
        {
            if (GetAppContext().compareCtx != nullptr)
            {
                std::vector<std::string> files;
                files.reserve(paths.size());
                for (const std::string& path : paths)
                    if (!IsDirectoryPath(path) && FileExists(path))
                        files.push_back(path);
                HandleCompareDrop(&GetAppContext(), files, dropX, dropY);
            }
            // Never fall back to viewer windows while Compare Mode owns the
            // frame — they would stay hidden and leak until mode changes.
            return;
        }
        OpenImageFiles(paths);
    }

#ifndef NDEBUG
    // (one file path per line; lines starting with '#' are skipped)
    // ========================================================================
    void LoadFilesFromFileList()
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
}
