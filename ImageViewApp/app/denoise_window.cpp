#include "app_common.h"
#include "app_config.h"
#include "app_fs.h"
#include "app_ui_common.h"
#include "fmt_trans_utils.h"
#include "denoise_window.h"
#include "viewer_session.h"
namespace Application
{
    static AppContext& appContext = GetAppContext();
    void RenderDenoiseWindow(ImageContext* imgCtx)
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
}
