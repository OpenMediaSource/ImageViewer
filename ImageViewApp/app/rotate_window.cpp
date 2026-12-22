#include "app_common.h"
#include "app_config.h"
#include "app_fs.h"
#include "app_ui_common.h"
#include "fmt_trans_utils.h"
#include "rotate_window.h"
#include "viewer_session.h"
namespace Application
{
    static AppContext& appContext = GetAppContext();
    // Rotate is a CPU-only Operation dialog: ImageProcess::RotateImage remaps
    // 90/180/270 exactly (swapping the output dimensions) and rotates custom
    // angles inside the source-size canvas, filling uncovered corners with
    // black. The worker runs on RGBA8 and converts back to the output format.
    void RenderRotateWindow(ImageContext* imgCtx)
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
}
