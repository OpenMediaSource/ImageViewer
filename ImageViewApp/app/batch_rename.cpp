// Batch rename mode - ImGui panel only.
//
// Scanning, validation and the worker live in rename_job.cpp. This file keeps
// UI state and performs the one-time sync of open/recent paths after a
// successful run.

#include "batch_rename.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "image_loader.h"
#include "imageutils.h"
#include "job_utils.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Application
{
    BatchRenameContext* CreateBatchRenameContext(
        const std::vector<int>& supportedFormats,
        const std::string& defaultInputDir)
    {
        BatchRenameContext* batchCtx = new BatchRenameContext();
        batchCtx->supportedFormats = supportedFormats;
        batchCtx->job.imageFormats = supportedFormats;
        if (!defaultInputDir.empty())
            batchCtx->job.settings.inputDir = defaultInputDir;
        return batchCtx;
    }

    void DestroyBatchRenameContext(BatchRenameContext*& batchCtx)
    {
        if (!batchCtx)
            return;
        batchCtx->job.Cancel();
        batchCtx->job.Join();
        delete batchCtx;
        batchCtx = nullptr;
    }

    namespace
    {
        bool RenamePathsEqual(const std::string& left,
            const std::string& right)
        {
            return NormalizePathForCompare(left)
                == NormalizePathForCompare(right);
        }

        void SyncRenamedPaths(AppContext* appCtx, BatchRenameJob& job)
        {
            if (!appCtx || job.pathsSynced || job.progress.running.load())
                return;

            std::vector<std::pair<std::string, std::string>> pairs;
            {
                std::lock_guard<std::mutex> lock(
                    job.progress.resultMutex);
                pairs = job.renamedPairs;
            }

            if (!pairs.empty())
            {
                auto replacePath = [&pairs](std::string& path) {
                    if (path.empty())
                        return;
                    for (const auto& pair : pairs)
                    {
                        if (RenamePathsEqual(path, pair.first))
                        {
                            path = pair.second;
                            break;
                        }
                    }
                };

                replacePath(appCtx->openPath);
                for (std::size_t i = 0; i < appCtx->imageBits.size(); ++i)
                {
                    if (!appCtx->imageBits.test(i))
                        continue;
                    ImageContext* imgCtx = appCtx->imageContext[i];
                    if (imgCtx)
                        replacePath(imgCtx->path);
                }
                for (std::string& recent : appCtx->recentFiles)
                    replacePath(recent);

                std::vector<std::string> uniqueRecent;
                uniqueRecent.reserve(appCtx->recentFiles.size());
                std::unordered_set<std::string> seen;
                for (const std::string& recent : appCtx->recentFiles)
                {
                    const std::string key =
                        NormalizePathForCompare(recent);
                    if (seen.insert(key).second)
                        uniqueRecent.push_back(recent);
                }
                while (uniqueRecent.size()
                    > static_cast<std::size_t>(AppContext::kMaxRecentFiles))
                    uniqueRecent.pop_back();
                appCtx->recentFiles.swap(uniqueRecent);
            }

            job.pathsSynced = true;
        }

        const char* RenamePreviewStatusText(int previewStatus)
        {
            switch (previewStatus)
            {
            case RENAME_PREVIEW_UNCHANGED:
                return _T("Unchanged");
            case RENAME_PREVIEW_CONFLICT:
                return _T("Conflict");
            case RENAME_PREVIEW_INVALID:
                return _T("Invalid");
            default:
                return _T("Ready");
            }
        }

        ImVec4 RenamePreviewStatusColor(int previewStatus)
        {
            switch (previewStatus)
            {
            case RENAME_PREVIEW_UNCHANGED:
                return ImVec4(0.65f, 0.65f, 0.65f, 1.0f);
            case RENAME_PREVIEW_CONFLICT:
                return ImVec4(1.0f, 0.75f, 0.25f, 1.0f);
            case RENAME_PREVIEW_INVALID:
                return ImVec4(1.0f, 0.45f, 0.35f, 1.0f);
            default:
                return ImVec4(0.45f, 0.9f, 0.45f, 1.0f);
            }
        }
    }

    void RenderBatchRenameWindow(BatchRenameContext* batchCtx,
        AppContext* appCtx)
    {
        BatchRenameJob& job = batchCtx->job;
        SyncRenamedPaths(appCtx, job);

        const bool running = job.progress.running.load();
        const ImVec2 viewportSize = ImGui::GetMainViewport()->Size;
        const float menuBarHeight = ImGui::GetFrameHeight();
        ImGui::SetNextWindowPos(ImVec2(0, menuBarHeight), ImGuiCond_Always);
        ImGui::SetNextWindowSize(
            ImVec2(viewportSize.x, viewportSize.y - menuBarHeight),
            ImGuiCond_Always);
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoMove
            | ImGuiWindowFlags_NoCollapse
            | ImGuiWindowFlags_NoSavedSettings;
        char windowLabel[128];
        snprintf(windowLabel, sizeof(windowLabel), "%s##batchRename",
            _T("Batch Image Rename"));
        if (!ImGui::Begin(windowLabel, nullptr, flags))
        {
            ImGui::End();
            return;
        }

        auto renderInputDir = [&]() {
            ImGui::TextUnformatted(_T("Input Directory"));
            ImGui::SameLine();
            char inputDirBuf[512] = {};
            strncpy(inputDirBuf, job.settings.inputDir.c_str(),
                sizeof(inputDirBuf) - 1);
            ImGui::PushItemWidth(400);
            if (ImGui::InputText("##batchRenameInputDir", inputDirBuf,
                sizeof(inputDirBuf)))
            {
                job.settings.inputDir = inputDirBuf;
            }
            ImGui::PopItemWidth();
            ImGui::SameLine();
            if (ImGui::Button(_T("Browse##batchRenameInput")))
            {
                IGFD::FileDialogConfig config;
                config.path = job.settings.inputDir.empty()
                    ? "." : job.settings.inputDir;
                ImGuiFileDialog::Instance()->OpenDialog(
                    "BatchRenameInputDirDlgKey", _T("Choose Directory"),
                    nullptr, config);
            }
        };

        // ---- Source settings ----
        ImGui::SeparatorText(_T("Src Settings"));
        if (running)
            ImGui::BeginDisabled();
        renderInputDir();
        ImGui::SameLine();
        HelpMarker(_T("Scans this directory only; subdirectories are not included."));

        const char* filterItems[] = {
            _T("Images"), _T("All Files")
        };
        ImGui::TextUnformatted(_T("File Filter"));
        ImGui::SameLine();
        ImGui::PushItemWidth(160);
        if (ImGui::Combo("##batchRenameFilter",
            &job.settings.filterMode, filterItems,
            IM_COUNTOF(filterItems)))
        {
            job.settings.filterMode = std::max(0, std::min(1,
                job.settings.filterMode));
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        HelpMarker(_T("Images scans supported image extensions. "
            "All Files scans every regular file."));
        if (running)
            ImGui::EndDisabled();

        if (ImGuiFileDialog::Instance()->IsOpened(
            "BatchRenameInputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display(
            "BatchRenameInputDirDlgKey", ImGuiWindowFlags_NoCollapse,
            Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                job.settings.inputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }

        // ---- Rename settings ----
        ImGui::SeparatorText(_T("Rename Settings"));
        if (running)
            ImGui::BeginDisabled();

        ImGui::TextUnformatted(_T("Name Template"));
        ImGui::SameLine();
        char templateBuf[256] = {};
        strncpy(templateBuf, job.settings.nameTemplate.c_str(),
            sizeof(templateBuf) - 1);
        ImGui::PushItemWidth(320);
        if (ImGui::InputText("##batchRenameTemplate", templateBuf,
            sizeof(templateBuf)))
        {
            job.settings.nameTemplate = templateBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        HelpMarker(_T("Use {name} for the original stem and {index} for "
            "the sequence number. The extension is preserved."));

        const bool usesIndex =
            job.settings.nameTemplate.find("{index}") != std::string::npos;
        if (!usesIndex)
            ImGui::BeginDisabled();

        ImGui::TextUnformatted(_T("Start Index"));
        ImGui::SameLine();
        ImGui::PushItemWidth(100);
        if (ImGui::InputInt("##batchRenameStartIndex",
            &job.settings.startIndex))
        {
            job.settings.startIndex = std::max(0, job.settings.startIndex);
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();

        ImGui::TextUnformatted(_T("Number Width"));
        ImGui::SameLine();
        ImGui::PushItemWidth(100);
        if (ImGui::InputInt("##batchRenameNumberWidth",
            &job.settings.numberWidth))
        {
            job.settings.numberWidth = std::max(1, std::min(12,
                job.settings.numberWidth));
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        HelpMarker(_T("Zero-pads {index}. A width of 4 turns 1 into 0001."));

        if (!usesIndex)
            ImGui::EndDisabled();

        const char* conflictItems[] = {
            _T("Skip Conflicts"), _T("Auto Number")
        };
        ImGui::TextUnformatted(_T("Conflict Policy"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        if (ImGui::Combo("##batchRenameConflictPolicy",
            &job.settings.conflictPolicy, conflictItems,
            IM_COUNTOF(conflictItems)))
        {
            job.settings.conflictPolicy = std::max(0, std::min(1,
                job.settings.conflictPolicy));
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        HelpMarker(_T("Conflicts can be skipped or auto-numbered. "
            "Existing files are never overwritten."));

        if (running)
            ImGui::EndDisabled();

        job.EnsurePreview();

        if (!job.items.empty())
        {
            const std::string example =
                ImageUtils::GetFileName(job.items[0].outFile);
            if (!example.empty())
            {
                ImGui::TextUnformatted(_T("Example"));
                ImGui::SameLine();
                ImGui::TextUnformatted(example.c_str());
            }
        }

        // ---- Scan / start / cancel ----
        ImGui::SeparatorText(_T("Dir Operation"));
        if (running)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Scan Files"), ImVec2(200, 0)) && !running)
            job.ScanFiles();
        if (running)
            ImGui::EndDisabled();

        char confirmLabel[128];
        snprintf(confirmLabel, sizeof(confirmLabel),
            "%s##batchRenameConfirm", _T("Confirm Rename"));

        const bool canStart = job.CanStart();
        const bool startDisabled = running || !canStart;
        if (startDisabled)
            ImGui::BeginDisabled();
        ImGui::SameLine();
        if (ImGui::Button(_T("Start Rename"), ImVec2(200, 0)) && canStart)
            ImGui::OpenPopup(confirmLabel);
        if (startDisabled)
            ImGui::EndDisabled();

        if (running)
        {
            ImGui::SameLine();
            if (job.finalizing.load())
            {
                ImGui::TextUnformatted(_T("Finalizing..."));
            }
            else if (ImGui::Button(_T("Cancel"), ImVec2(200, 0)))
            {
                job.Cancel();
                job.Join();
            }
        }

        if (ImGui::BeginPopupModal(confirmLabel, nullptr,
            ImGuiWindowFlags_AlwaysAutoResize))
        {
            const int actionable = job.CountActionable();
            const int conflicts = job.CountPreviewStatus(
                RENAME_PREVIEW_CONFLICT);
            const int unchanged = job.CountPreviewStatus(
                RENAME_PREVIEW_UNCHANGED);
            ImGui::Text(_T("Rename %d file(s) in:"), actionable);
            ImGui::TextWrapped("%s", job.settings.inputDir.c_str());
            if (job.settings.filterMode == RENAME_FILTER_ALL_FILES)
            {
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                    "%s", _T("All Files includes non-image files."));
            }
            if (conflicts > 0)
            {
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                    _T("%d conflicts will be skipped."), conflicts);
            }
            if (unchanged > 0)
            {
                ImGui::TextColored(ImVec4(0.65f, 0.65f, 0.65f, 1.0f),
                    _T("%d unchanged files will be skipped."), unchanged);
            }
            ImGui::TextUnformatted(_T("This operation cannot be undone."));
            if (ImGui::Button(_T("Start Rename"), ImVec2(160, 0)))
            {
                job.Start();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(_T("Cancel"), ImVec2(160, 0)))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (!running)
        {
            if (job.scanSignature.empty())
            {
                ImGui::TextUnformatted(_T("Scan Files first."));
            }
            else if (job.scanSignature != job.BuildScanSignature())
            {
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                    "%s", _T("Settings changed. Scan Files again before starting."));
            }
            else if (!job.scanMessage.empty())
            {
                ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                    "%s", job.scanMessage.c_str());
            }
            else
            {
                const int invalid = job.CountPreviewStatus(
                    RENAME_PREVIEW_INVALID);
                const int actionable = job.CountActionable();
                const int conflicts = job.CountPreviewStatus(
                    RENAME_PREVIEW_CONFLICT);
                if (invalid > 0)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                        "%s", _T("Fix invalid file names before starting."));
                }
                else if (actionable == 0)
                {
                    ImGui::TextUnformatted(_T("No files to rename."));
                }
                else if (conflicts > 0)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                        _T("%d conflicts will be skipped."), conflicts);
                }
            }
        }

        const int total = job.progress.total.load();
        const int current = job.progress.current.load();
        ImGui::ProgressBar(static_cast<float>(
            job.progress.progress.load()) / 100.0f, ImVec2(-1.0f, 0.0f));
        ImGui::Text(_T("%d / %d  Success: %d  Failed: %d  Skipped: %d"),
            current, total, job.progress.successCount.load(),
            job.progress.failCount.load(), job.skippedCount.load());
        if (running)
        {
            ImGui::SameLine();
            ImGui::TextUnformatted(job.finalizing.load()
                ? _T("Finalizing...") : _T("Renaming files..."));
        }

        // ---- Result table ----
        ImGui::SeparatorText(_T("Rename Result"));
        if (!job.items.empty())
        {
            const float textBaseHeight = ImGui::GetTextLineHeight();
            const ImVec2 outerSize = ImVec2(0.0f, textBaseHeight * 10);
            static const ImGuiTableFlags tableFlags =
                ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg
                | ImGuiTableFlags_BordersOuter
                | ImGuiTableFlags_BordersV
                | ImGuiTableFlags_Resizable
                | ImGuiTableFlags_Reorderable
                | ImGuiTableFlags_Hideable;
            const int fileCount = static_cast<int>(job.items.size());
            if (ImGui::BeginTable("##batchRenameProcessTable", 4,
                tableFlags, outerSize))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Src",
                    ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn(_T("New Name"),
                    ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn(_T("Result"),
                    ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn(_T("Message"),
                    ImGuiTableColumnFlags_None);
                ImGui::TableHeadersRow();

                ImGuiListClipper clipper;
                clipper.Begin(fileCount);
                while (clipper.Step())
                {
                    for (int row = clipper.DisplayStart;
                        row < clipper.DisplayEnd; ++row)
                    {
                        std::string inFile;
                        std::string outFile;
                        std::string previewMessage;
                        std::string errorMessage;
                        int previewStatus = RENAME_PREVIEW_READY;
                        int runStatus = RENAME_RUN_PENDING;
                        {
                            std::lock_guard<std::mutex> lock(
                                job.progress.resultMutex);
                            const RenameFileItem& item = job.items[row];
                            inFile = item.inFile;
                            outFile = item.outFile;
                            previewMessage = item.previewMessage;
                            errorMessage = item.errorMessage;
                            previewStatus = item.previewStatus;
                            runStatus = item.runStatus;
                        }

                        const std::string outName =
                            ImageUtils::GetFileName(outFile);
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::Text("%s", inFile.c_str());
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextUnformatted(outName.c_str());
                        ImGui::TableSetColumnIndex(2);

                        if (runStatus == RENAME_RUN_SUCCESS)
                        {
                            ImGui::TextColored(
                                ImVec4(0.45f, 0.9f, 0.45f, 1.0f),
                                "%s", _T("Success"));
                        }
                        else if (runStatus == RENAME_RUN_FAILED)
                        {
                            ImGui::TextColored(
                                ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                                "%s", _T("Failed"));
                        }
                        else if (runStatus == RENAME_RUN_CANCELLED)
                        {
                            ImGui::TextColored(
                                ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                                "%s", _T("Cancelled"));
                        }
                        else if (runStatus == RENAME_RUN_SKIPPED)
                        {
                            ImGui::TextColored(
                                ImVec4(0.65f, 0.65f, 0.65f, 1.0f),
                                "%s", _T("Skipped"));
                        }
                        else
                        {
                            ImGui::TextColored(
                                RenamePreviewStatusColor(previewStatus),
                                "%s", RenamePreviewStatusText(previewStatus));
                        }

                        ImGui::TableSetColumnIndex(3);
                        const std::string& message =
                            (runStatus == RENAME_RUN_FAILED
                                || runStatus == RENAME_RUN_CANCELLED)
                            ? errorMessage : previewMessage;
                        ImGui::Text("%s", message.c_str());
                    }
                }
                ImGui::EndTable();
            }
        }

        ImGui::End();
    }

} // namespace Application
