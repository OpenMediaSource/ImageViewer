#include "app_common.h"
#include "app_config.h"
#include "app_fs.h"
#include "app_ui_common.h"
#include "fmt_trans_utils.h"
#include "scale_window.h"
#include "viewer_session.h"
namespace Application
{
    static AppContext& appContext = GetAppContext();
    void RenderScaleWindow(ImageContext* imgCtx)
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
}
