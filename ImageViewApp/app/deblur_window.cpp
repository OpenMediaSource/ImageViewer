#include "app_common.h"
#include "app_config.h"
#include "app_fs.h"
#include "app_ui_common.h"
#include "fmt_trans_utils.h"
#include "deblur_window.h"
#include "viewer_session.h"
namespace Application
{
    static AppContext& appContext = GetAppContext();
    // Deblur is the only Operation dialog whose work has no CPU counterpart:
    // ImageViewLib has no deblur filter, so the whole feature lives in the
    // imagegl plugin (Anime4K deblur chain). The dialog therefore leads with the
    // plugin state instead of offering an algorithm list that would silently do
    // nothing.
    void RenderDeblurWindow(ImageContext* imgCtx)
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
}
