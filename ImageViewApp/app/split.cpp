// Per-image "Split Frames" window. All business state and the worker live in
// split_job.h/.cpp; this file only renders the panel and edits its settings.

#include "split.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "image_loader.h"
#include "imageformat.h"
#include "imageutils.h"
#include "split_job.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <mutex>

namespace Application
{
    namespace
    {
        std::string SplitTrim(const std::string& text)
        {
            size_t start = 0;
            while (start < text.size()
                && (text[start] == ' ' || text[start] == '\t'))
            {
                ++start;
            }
            size_t end = text.size();
            while (end > start
                && (text[end - 1] == ' ' || text[end - 1] == '\t'))
            {
                --end;
            }
            return text.substr(start, end - start);
        }

        std::string SplitSourceDir(const std::string& path)
        {
            const size_t pos = path.find_last_of("/\\");
            if (pos == std::string::npos)
                return std::string(".");
            if (pos == 0)
                return path.substr(0, 1);
            return path.substr(0, pos);
        }

        std::string SplitFormatBytes(long long bytes)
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

        const char* SplitStatusText(int status)
        {
            switch (status)
            {
            case SPLIT_STATUS_SUCCESS: return _T("Success");
            case SPLIT_STATUS_FAILED: return _T("Failed");
            case SPLIT_STATUS_SKIPPED: return _T("Skipped");
            default: return _T("Pending");
            }
        }

        ImVec4 SplitStatusColor(int status)
        {
            switch (status)
            {
            case SPLIT_STATUS_SUCCESS:
                return ImVec4(0.45f, 0.90f, 0.45f, 1.0f);
            case SPLIT_STATUS_FAILED:
                return ImVec4(1.00f, 0.45f, 0.35f, 1.0f);
            case SPLIT_STATUS_SKIPPED:
                return ImVec4(0.95f, 0.80f, 0.30f, 1.0f);
            default:
                return ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
            }
        }
    } // namespace

    void RenderSplitWindow(ImageContext* imgCtx)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 windowPos = ImVec2(frameSize.x * 0.60f, frameSize.y * 0.10f);
        ImVec2 windowSize = ImVec2(560.0f, 640.0f);
        if (windowPos.x + windowSize.x > frameSize.x)
            windowPos.x = std::max(20.0f, frameSize.x - windowSize.x - 20.0f);
        if (windowPos.y + windowSize.y > frameSize.y)
            windowPos.y = std::max(20.0f, frameSize.y - windowSize.y - 20.0f);
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(480.0f, 520.0f),
            ImVec2(FLT_MAX, FLT_MAX));

        char winBuf[160];
        snprintf(winBuf, sizeof(winBuf), "%s - ImageID %d##split%d",
            _T("Split Frames Window"), imgCtx->imageID, imgCtx->imageID);
        if (!ImGui::Begin(winBuf, &imgCtx->splitOpen))
        {
            ImGui::End();
            return;
        }

        SplitJob& job = imgCtx->split;
        if (!job.outputDirInitialized)
        {
            job.settings.outputDir = SplitSourceDir(imgCtx->path);
            job.outputDirInitialized = true;
        }

        // Rebuild the plan only when the source settings or naming options
        // changed. Building every frame would be wasteful for large files.
        const std::string signature = SplitJob::BuildSignature(imgCtx->path,
            imgCtx->format, imgCtx->width, imgCtx->height, imgCtx->fileSize,
            job.settings);
        if (!job.IsRunning() && signature != job.planSignature)
        {
            job.BuildPlan(imgCtx->path, imgCtx->format, imgCtx->width,
                imgCtx->height, imgCtx->fileSize);
        }

        const bool running = job.IsRunning();
        const ImVec4 okColor(0.35f, 0.85f, 0.45f, 1.0f);
        const ImVec4 warnColor(1.0f, 0.75f, 0.20f, 1.0f);

        // ---- Source ----
        ImGui::SeparatorText(_T("Source"));
        if (ImGui::BeginTable("##splitSrc", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 110.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            auto row = [](const char* label) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(label);
                ImGui::TableSetColumnIndex(1);
            };

            row(_T("File"));
            ImGui::TextWrapped("%s",
                ImageUtils::GetFileName(imgCtx->path).c_str());

            row(_T("Format"));
            ImGui::TextUnformatted(
                Format::MapFormatToString(imgCtx->format).c_str());

            row(_T("Size"));
            ImGui::Text("%d x %d", imgCtx->width, imgCtx->height);

            row(_T("Frame bytes"));
            if (job.frameBytes > 0)
                ImGui::Text("%s", SplitFormatBytes(
                    static_cast<long long>(job.frameBytes)).c_str());
            else
                ImGui::TextDisabled("-");

            row(_T("Total frames"));
            ImGui::Text("%d", job.frameCount);

            row(_T("Current frame"));
            if (imgCtx->frameCount > 0)
                ImGui::Text("%d / %d", imgCtx->currentFrame + 1,
                    imgCtx->frameCount);
            else
                ImGui::TextDisabled("-");

            ImGui::EndTable();
        }

        // ---- Validation status ----
        const bool imageReady = imgCtx->hasImageLoaded
            && !imgCtx->image.Empty()
            && !Format::IsNormalFormat(imgCtx->format)
            && job.frameCount > 1;

        if (!job.planValid)
        {
            if (!job.planMessage.empty())
                ImGui::TextColored(warnColor, "%s", job.planMessage.c_str());
            else
                ImGui::TextColored(warnColor, "%s",
                    _T("Set width/height/format and wait for the preview to load."));
        }
        else if (!imageReady)
        {
            ImGui::TextColored(warnColor, "%s",
                _T("Wait for the image preview to finish loading."));
        }
        else
        {
            ImGui::TextColored(okColor, "%s",
                _T("Ready to split."));
        }

        // ---- Output settings ----
        ImGui::SeparatorText(_T("Output"));
        if (running)
            ImGui::BeginDisabled();

        if (ImGui::BeginTable("##splitOut", 2,
            ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 110.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            auto row = [](const char* label) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(label);
                ImGui::TableSetColumnIndex(1);
            };

            row(_T("Directory"));
            {
                const float browseWidth = 96.0f;
                char dirBuf[512];
                snprintf(dirBuf, sizeof(dirBuf), "%s",
                    job.settings.outputDir.c_str());
                ImGui::SetNextItemWidth(
                    -(browseWidth + ImGui::GetStyle().ItemSpacing.x));
                ImGui::InputText("##splitOutDir", dirBuf, sizeof(dirBuf),
                    ImGuiInputTextFlags_ElideLeft);
                if (ImGui::IsItemDeactivatedAfterEdit())
                    job.settings.outputDir = SplitTrim(dirBuf);
                ImGui::SameLine();
                if (ImGui::Button(_T("Browse##splitOutDir"),
                    ImVec2(browseWidth, 0.0f)))
                {
                    char dlgKey[64];
                    snprintf(dlgKey, sizeof(dlgKey), "SplitDirDlg_%d",
                        imgCtx->imageID);
                    IGFD::FileDialogConfig config;
                    config.path = job.settings.outputDir.empty()
                        ? "." : job.settings.outputDir;
                    ImGuiFileDialog::Instance()->OpenDialog(dlgKey,
                        _T("Choose Directory"), nullptr, config);
                }
            }

            row(_T("Name Template"));
            {
                char nameBuf[256];
                snprintf(nameBuf, sizeof(nameBuf), "%s",
                    job.settings.nameTemplate.c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##splitNameTemplate", nameBuf,
                    sizeof(nameBuf));
                if (ImGui::IsItemDeactivatedAfterEdit())
                    job.settings.nameTemplate = SplitTrim(nameBuf);
                ImGui::SameLine();
                HelpMarker(_T(
                    "{name} is the source file stem and {index} is the "
                    "zero-padded frame number."));
            }

            row(_T("Start Index"));
            {
                ImGui::SetNextItemWidth(120.0f);
                if (ImGui::InputInt("##splitStartIndex",
                    &job.settings.startIndex, 0))
                {
                    if (job.settings.startIndex < 0)
                        job.settings.startIndex = 0;
                }
            }

            row(_T("Number Width"));
            {
                ImGui::SetNextItemWidth(120.0f);
                if (ImGui::InputInt("##splitNumberWidth",
                    &job.settings.numberWidth, 0))
                {
                    if (job.settings.numberWidth < 0)
                        job.settings.numberWidth = 0;
                    if (job.settings.numberWidth > 12)
                        job.settings.numberWidth = 12;
                }
                ImGui::SameLine();
                HelpMarker(_T(
                    "Zero-pads {index}. A width of 4 turns 1 into 0001."));
            }

            row(_T("Options"));
            ImGui::Checkbox(_T("Skip existing files"),
                &job.settings.skipExisting);

            ImGui::EndTable();
        }

        if (running)
            ImGui::EndDisabled();

        // ---- File dialog ----
        {
            char dlgKey[64];
            snprintf(dlgKey, sizeof(dlgKey), "SplitDirDlg_%d", imgCtx->imageID);
            if (ImGuiFileDialog::Instance()->IsOpened(dlgKey))
            {
                ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                    ImGuiCond_FirstUseEver);
            }
            if (ImGuiFileDialog::Instance()->Display(dlgKey,
                    ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
            {
                if (ImGuiFileDialog::Instance()->IsOk())
                {
                    job.settings.outputDir =
                        ImGuiFileDialog::Instance()->GetCurrentPath();
                }
                ImGuiFileDialog::Instance()->Close();
            }
        }

        // ---- Actions ----
        ImGui::SeparatorText(_T("Split"));
        const bool canStart = imageReady && job.CanStart();
        if (!canStart)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Split All Frames"), ImVec2(200.0f, 0.0f)))
            job.Start();
        if (!canStart)
            ImGui::EndDisabled();

        if (running)
        {
            ImGui::SameLine();
            if (ImGui::Button(_T("Cancel"), ImVec2(120.0f, 0.0f)))
                job.Cancel();
        }

        if (running || job.progress.current.load() > 0)
        {
            const int current = job.progress.current.load();
            const int total = job.progress.total.load();
            char overlay[64];
            snprintf(overlay, sizeof(overlay), "%d / %d", current, total);
            ImGui::ProgressBar(
                static_cast<float>(job.progress.progress.load()) / 100.0f,
                ImVec2(-1.0f, 0.0f), overlay);
            ImGui::Text(_T("Success: %d  Failed: %d  Skipped: %d"),
                job.progress.successCount.load(),
                job.progress.failCount.load(),
                job.skippedCount.load());
        }
        else
        {
            ImGui::TextDisabled(_T("No split yet"));
        }

        // ---- Planned / result table ----
        ImGui::SeparatorText(_T("Frames"));
        if (job.items.empty())
        {
            ImGui::TextDisabled("%s",
                job.planMessage.empty()
                    ? _T("No frames to split.") : job.planMessage.c_str());
        }
        else
        {
            const float textBaseHeight = ImGui::GetTextLineHeight();
            const ImVec2 outerSize = ImVec2(0.0f, textBaseHeight * 10.0f);
            const ImGuiTableFlags tableFlags = ImGuiTableFlags_ScrollY
                | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter
                | ImGuiTableFlags_BordersV | ImGuiTableFlags_Resizable;
            if (ImGui::BeginTable("##splitItems", 3, tableFlags, outerSize))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn(_T("Frame"),
                    ImGuiTableColumnFlags_WidthFixed, 60.0f);
                ImGui::TableSetupColumn(_T("Output File"),
                    ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn(_T("Result"),
                    ImGuiTableColumnFlags_WidthFixed, 110.0f);
                ImGui::TableHeadersRow();

                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(job.items.size()));
                while (clipper.Step())
                {
                    for (int row = clipper.DisplayStart;
                        row < clipper.DisplayEnd; ++row)
                    {
                        int status = SPLIT_STATUS_NONE;
                        std::string message;
                        std::string outFile;
                        {
                            std::lock_guard<std::mutex> lock(
                                job.progress.resultMutex);
                            const SplitFrameItem& item = job.items[row];
                            status = item.status;
                            message = item.message;
                            outFile = item.outFile;
                        }

                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::Text("%d", job.items[row].index +
                            job.settings.startIndex);

                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextUnformatted(
                            ImageUtils::GetFileName(outFile).c_str());
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("%s", outFile.c_str());

                        ImGui::TableSetColumnIndex(2);
                        ImGui::TextColored(SplitStatusColor(status), "%s",
                            SplitStatusText(status));
                        if (!message.empty() && ImGui::IsItemHovered())
                            ImGui::SetTooltip("%s", message.c_str());
                    }
                }
                ImGui::EndTable();
            }
        }

        ImGui::End();
    }

} // namespace Application
