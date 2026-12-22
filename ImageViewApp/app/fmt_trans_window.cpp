#include "app_common.h"
#include "app_config.h"
#include "app_fs.h"
#include "app_ui_common.h"
#include "fmt_trans_utils.h"
#include "fmt_trans_window.h"
#include "viewer_session.h"
namespace Application
{
    static AppContext& appContext = GetAppContext();
    void RenderFmtTransSettingWindow(ImageContext* imgCtx)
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
}
