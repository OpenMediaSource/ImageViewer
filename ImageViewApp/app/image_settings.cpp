#include "app_common.h"
#include "app_ui_common.h"
#include "image_settings.h"

namespace Application
{
    // ========================================================================
    // Unified image file open entry (shared by dialog / drag-drop / recent files)
    // ========================================================================
    static std::vector<ImageContext*> g_manualSettingsPrompts;

    void QueueManualSettingsPrompt(ImageContext* imgCtx)
    {
        if (std::find(g_manualSettingsPrompts.begin(),
            g_manualSettingsPrompts.end(), imgCtx) == g_manualSettingsPrompts.end())
        {
            g_manualSettingsPrompts.push_back(imgCtx);
        }
    }

    void RemoveManualSettingsPrompt(ImageContext* imgCtx)
    {
        g_manualSettingsPrompts.erase(
            std::remove(g_manualSettingsPrompts.begin(),
                g_manualSettingsPrompts.end(), imgCtx),
            g_manualSettingsPrompts.end());
    }

    bool ShouldRenderManualSettingsPrompt(const ImageContext* imgCtx)
    {
        return !g_manualSettingsPrompts.empty() &&
            g_manualSettingsPrompts.front() == imgCtx;
    }

    // Must be called while an image window is current: OpenPopup/BeginPopupModal
    // use the current window's ID stack.
    void RenderManualSettingsPrompt()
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

    void ApplyManualImageSettings(ImageContext* imgCtx)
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

    void RenderImageSettingMenu(ImageContext* imgCtx)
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
}
