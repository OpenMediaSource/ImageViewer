#ifndef IMAGEVIEW_FILE_DIALOG_UTILS_H
#define IMAGEVIEW_FILE_DIALOG_UTILS_H

#include <algorithm>
#include <float.h>
#include "imgui.h"

namespace Application
{
    // ImGuiFileDialog windows that never receive an explicit size shrink to
    // their auto-fitted content (a few hundred pixels). These helpers give
    // every file dialog a usable default size and a minimum size that also
    // overrides a too-small size already persisted in imgui.ini.

    inline ImVec2 FileDialogViewportSize()
    {
        ImVec2 size = ImGui::GetMainViewport()->Size;
        if (size.x <= 0.0f || size.y <= 0.0f)
            size = ImGui::GetIO().DisplaySize;
        if (size.x <= 0.0f || size.y <= 0.0f)
            size = ImVec2(1280.0f, 800.0f);
        return size;
    }

    inline ImVec2 FileDialogMinSize()
    {
        const ImVec2 vp = FileDialogViewportSize();
        return ImVec2(std::min(720.0f, vp.x), std::min(480.0f, vp.y));
    }

    inline ImVec2 FileDialogDefaultSize()
    {
        const ImVec2 vp  = FileDialogViewportSize();
        const ImVec2 min = FileDialogMinSize();
        return ImVec2(
            std::min(std::max(vp.x * 0.65f, min.x), vp.x),
            std::min(std::max(vp.y * 0.65f, min.y), vp.y));
    }
}  // namespace Application

#endif  // IMAGEVIEW_FILE_DIALOG_UTILS_H
