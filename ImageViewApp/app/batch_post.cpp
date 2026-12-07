// Batch post-process mode — ImGui panel only.
//
// File scanning and the worker live in image_job.cpp (BatchPostJob). This file
// never touches the image pipeline directly.

#include "batch_post.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "imageplugin_client.h"
#include "imageformat.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace Application
{
    BatchPostContext* CreateBatchPostContext(
        const std::vector<int>& supportedFormats)
    {
        BatchPostContext* batchCtx = new BatchPostContext();

        for (int format : supportedFormats)
        {
            if (IsRawInputFormat(format))
                batchCtx->rawFormats.push_back(format);
        }

        int rawIndex = Format::GetFormatIndexIn(batchCtx->rawFormats,
            Format::IMAGE_FORMAT_RGB24);
        if (rawIndex < 0)
            rawIndex = 0;
        if (!batchCtx->rawFormats.empty())
            batchCtx->rawInputFormat = batchCtx->rawFormats[rawIndex];
        batchCtx->rawScope = FormatScopeForFormat(batchCtx->rawInputFormat);
        batchCtx->lastInIdx = rawIndex;
        batchCtx->curInIdx = rawIndex;
        return batchCtx;
    }

    void DestroyBatchPostContext(BatchPostContext*& batchCtx)
    {
        if (!batchCtx)
            return;
        batchCtx->job.Cancel();
        batchCtx->job.Join();
        delete batchCtx;
        batchCtx = nullptr;
    }

    void RenderBatchPostWindow(BatchPostContext* batchCtx)
    {
        BatchPostJob& job = batchCtx->job;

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
        snprintf(windowLabel, sizeof(windowLabel), "%s##batchPost",
            _T("Batch Image Post-process"));
        if (!ImGui::Begin(windowLabel, nullptr, flags))
        {
            ImGui::End();
            return;
        }

        auto renderInputDir = [&]() {
            ImGui::TextUnformatted(_T("Input Directory"));
            ImGui::SameLine();
            char inputDirBuf[512] = {};
            strncpy(inputDirBuf, job.inputDir.c_str(),
                sizeof(inputDirBuf) - 1);
            ImGui::PushItemWidth(400);
            if (ImGui::InputText("##batchPostInputDir", inputDirBuf,
                sizeof(inputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
            {
                job.inputDir = inputDirBuf;
            }
            ImGui::PopItemWidth();
            ImGui::SameLine();
            if (ImGui::Button(_T("Browse##batchPostInput")))
            {
                IGFD::FileDialogConfig config;
                config.path = job.inputDir.empty()
                    ? "." : job.inputDir;
                ImGuiFileDialog::Instance()->OpenDialog(
                    "BatchPostInputDirDlgKey", _T("Choose Directory"),
                    nullptr, config);
            }
        };

        // ---- Source settings ----
        ImGui::SeparatorText(_T("Src Settings"));
        if (ImGui::BeginTabBar("##batchPostFormatTabs"))
        {
            if (ImGui::BeginTabItem(_T("JPEG")))
            {
                job.settings.inputFormat = Format::IMAGE_FORMAT_JPEG;
                renderInputDir();
                ImGui::SameLine();
                HelpMarker(_T("Scan files with JPEG extensions in this directory"));
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(_T("PNG")))
            {
                job.settings.inputFormat = Format::IMAGE_FORMAT_PNG;
                renderInputDir();
                ImGui::SameLine();
                HelpMarker(_T("Scan files with PNG extensions in this directory"));
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(_T("TIFF")))
            {
                job.settings.inputFormat = Format::IMAGE_FORMAT_TIFF;
                renderInputDir();
                ImGui::SameLine();
                HelpMarker(_T("Scan files with TIFF extensions in this directory"));
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(_T("WebP")))
            {
                job.settings.inputFormat = Format::IMAGE_FORMAT_WEBP;
                renderInputDir();
                ImGui::SameLine();
                HelpMarker(_T("Scan files with WebP extensions in this directory"));
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(_T("YUV/RGB")))
            {
                renderInputDir();
                ImGui::SameLine();

                ImGui::TextUnformatted(_T("Width"));
                ImGui::SameLine();
                ImGui::PushItemWidth(100);
                ImGui::InputInt("##batchPostRawWidth", &job.settings.inputWidth);
                ImGui::PopItemWidth();
                job.settings.inputWidth = std::max(1, std::min(
                    job.settings.inputWidth, kMaxScaleDimension));

                ImGui::SameLine();
                ImGui::TextUnformatted(_T("Height"));
                ImGui::SameLine();
                ImGui::PushItemWidth(100);
                ImGui::InputInt("##batchPostRawHeight", &job.settings.inputHeight);
                ImGui::PopItemWidth();
                job.settings.inputHeight = std::max(1, std::min(
                    job.settings.inputHeight, kMaxScaleDimension));

                if (!batchCtx->rawFormats.empty())
                {
                    batchCtx->lastInIdx = std::max(0, std::min(
                        batchCtx->lastInIdx,
                        static_cast<int>(batchCtx->rawFormats.size()) - 1));
                    batchCtx->curInIdx = std::max(0, std::min(
                        batchCtx->curInIdx,
                        static_cast<int>(batchCtx->rawFormats.size()) - 1));

                    ImGui::SameLine();
                    ImGui::TextUnformatted(_T("Format"));
                    ImGui::SameLine();
                    RenderFormatScopeCombo("##batchPostRawScope",
                        &batchCtx->rawScope, batchCtx->rawFormats,
                        batchCtx->rawInputFormat, 96.0f);
                    std::vector<int> scopeItems = BuildScopeFormatList(
                        batchCtx->rawFormats, batchCtx->rawScope,
                        batchCtx->rawInputFormat);
                    ImGui::SameLine();
                    const int previewFormat =
                        batchCtx->rawFormats[batchCtx->lastInIdx];
                    const std::string preview = Format::MapFormatToString(
                        previewFormat) + FormatCapabilitySuffix(previewFormat);
                    ImGui::PushItemWidth(140);
                    if (ImGui::BeginCombo("##batchPostRawFormat",
                        preview.c_str()))
                    {
                        for (int item = 0;
                            item < static_cast<int>(scopeItems.size());
                            ++item)
                        {
                            const int format = scopeItems[item];
                            const bool selected =
                                batchCtx->rawFormats[batchCtx->curInIdx] == format;
                            const std::string label =
                                Format::MapFormatToString(format) +
                                FormatCapabilitySuffix(format);
                            if (ImGui::Selectable(label.c_str(), selected))
                            {
                                batchCtx->curInIdx = Format::GetFormatIndexIn(
                                    batchCtx->rawFormats, format);
                            }
                            if (selected)
                                ImGui::SetItemDefaultFocus();
                        }
                        ImGui::EndCombo();
                    }
                    ImGui::PopItemWidth();
                    if (batchCtx->lastInIdx != batchCtx->curInIdx)
                        batchCtx->rawInputFormat =
                        batchCtx->rawFormats[batchCtx->curInIdx];
                    batchCtx->lastInIdx = batchCtx->curInIdx;
                    job.settings.inputFormat = batchCtx->rawInputFormat;
                }

                ImGui::SameLine();
                HelpMarker(_T("Raw pixel files use the selected width, height "
                    "and format"));
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        if (ImGuiFileDialog::Instance()->IsOpened("BatchPostInputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("BatchPostInputDirDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                job.inputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }

        // ---- Post-process settings ----
        // The op has no CPU path, so the panel explains itself when the plugin
        // cannot provide it instead of offering a dead start button.
        ImGui::SeparatorText(_T("Post Settings"));
        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        const bool postReady = client.Available() &&
            client.HasOp(IVP_OP_POSTPROCESS);

        const char* denoiseItems[] = {
            _T("Off"), _T("Bilateral - Mean"), _T("Bilateral - Median"),
            _T("Bilateral - Mode")
        };
        const int denoiseCodes[] = {
            IVP_DENOISE_OFF, IVP_DENOISE_BILATERAL_MEAN,
            IVP_DENOISE_BILATERAL_MEDIAN, IVP_DENOISE_BILATERAL_MODE
        };
        const char* sharpenItems[] = {
            _T("Off"), _T("Deblur - Original"), _T("Deblur - DoG")
        };
        const int sharpenCodes[] = {
            IVP_SHARPEN_OFF, IVP_SHARPEN_DEBLUR_ORIGINAL,
            IVP_SHARPEN_DEBLUR_DOG
        };
        auto FindCode = [](const int* codes, int count, int value) {
            for (int i = 0; i < count; ++i)
            {
                if (codes[i] == value)
                    return i;
            }
            return 0;
        };

        ImGui::TextUnformatted(_T("Denoise"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        int denoiseIdx = FindCode(denoiseCodes, IM_COUNTOF(denoiseCodes),
            job.settings.denoise);
        if (ImGui::Combo("##batchPostDenoise", &denoiseIdx,
            denoiseItems, IM_COUNTOF(denoiseItems)))
        {
            job.settings.denoise = denoiseCodes[denoiseIdx];
        }
        ImGui::PopItemWidth();

        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Sharpen"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        int sharpenIdx = FindCode(sharpenCodes, IM_COUNTOF(sharpenCodes),
            job.settings.sharpen);
        if (ImGui::Combo("##batchPostSharpen", &sharpenIdx,
            sharpenItems, IM_COUNTOF(sharpenItems)))
        {
            job.settings.sharpen = sharpenCodes[sharpenIdx];
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        HelpMarker(_T("Denoise runs before sharpen in one plugin pass."));

        if (!postReady)
        {
            const std::string& why = client.LastError();
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                why.empty()
                    ? _T("Post-process requires the imagegl plugin")
                    : why.c_str());
        }
        else if (!job.settings.HasStage())
        {
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f), "%s",
                _T("Select at least one stage (denoise or sharpen)."));
        }

        // ---- Output settings ----
        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, job.outputDir.c_str(),
            sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(400);
        if (ImGui::InputText("##batchPostOutputDir", outputDirBuf,
            sizeof(outputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.outputDir = outputDirBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##batchPostOutput")))
        {
            IGFD::FileDialogConfig config;
            config.path = job.outputDir.empty()
                ? "." : job.outputDir;
            ImGuiFileDialog::Instance()->OpenDialog(
                "BatchPostOutputDirDlgKey", _T("Choose Directory"),
                nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("BatchPostOutputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("BatchPostOutputDirDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                job.outputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }
        ImGui::SameLine();
        ImGui::Text(_T("Naming: <name>%s.<original extension>"),
            kPostSuffix);

        // ---- Scan / start / cancel ----
        ImGui::SeparatorText(_T("Dir Operation"));
        if (running)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Scan Files"), ImVec2(200, 0)) && !running)
        {
            job.ScanFiles();
        }
        if (running)
            ImGui::EndDisabled();

        const bool canStart = job.CanStart();
        const bool startDisabled = running || !canStart || !postReady;
        if (startDisabled)
            ImGui::BeginDisabled();
        ImGui::SameLine();
        if (ImGui::Button(_T("Start Post-process"), ImVec2(200, 0)) &&
            canStart && postReady)
        {
            job.Start();
        }
        if (startDisabled)
            ImGui::EndDisabled();

        if (running)
        {
            ImGui::SameLine();
            if (ImGui::Button(_T("Cancel"), ImVec2(200, 0)))
            {
                job.Cancel();
                job.Join();
            }
        }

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

        const int total = job.progress.total.load();
        const int current = job.progress.current.load();
        ImGui::ProgressBar(static_cast<float>(job.progress.progress.load())
            / 100.0f, ImVec2(-1.0f, 0.0f));
        ImGui::Text(_T("%d / %d  Success: %d  Failed: %d"),
            current, total, job.progress.successCount.load(),
            job.progress.failCount.load());

        // ---- Result table ----
        ImGui::SeparatorText(_T("Post-process Result"));
        if (!job.items.empty())
        {
            const float textBaseHeight = ImGui::GetTextLineHeight();
            const ImVec2 outerSize = ImVec2(0.0f, textBaseHeight * 10);
            static const ImGuiTableFlags tableFlags =
                ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersV |
                ImGuiTableFlags_Resizable | ImGuiTableFlags_Reorderable |
                ImGuiTableFlags_Hideable;
            const int fileCount = static_cast<int>(job.items.size());
            if (ImGui::BeginTable("##batchPostProcessTable", 4,
                tableFlags, outerSize))
            {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Src", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Dst", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Result", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Message", ImGuiTableColumnFlags_None);
                ImGui::TableHeadersRow();

                ImGuiListClipper clipper;
                clipper.Begin(fileCount);
                while (clipper.Step())
                {
                    for (int row = clipper.DisplayStart;
                        row < clipper.DisplayEnd; ++row)
                    {
                        int proStatus = BATCH_STATUS_NONE;
                        std::string errorMessage;
                        {
                            std::lock_guard<std::mutex> lock(
                                job.progress.resultMutex);
                            proStatus = job.items[row].proStatus;
                            errorMessage = job.items[row].errorMessage;
                        }

                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::Text("%s", job.items[row].inFile.c_str());
                        ImGui::TableSetColumnIndex(1);
                        ImGui::Text("%s", job.items[row].outFile.c_str());
                        ImGui::TableSetColumnIndex(2);
                        if (proStatus == BATCH_STATUS_SUCCESS)
                        {
                            ImGui::TextColored(
                                ImVec4(0.45f, 0.9f, 0.45f, 1.0f),
                                "%s", _T("Success"));
                        }
                        else if (proStatus == BATCH_STATUS_FAILED)
                        {
                            ImGui::TextColored(
                                ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                                "%s", _T("Failed"));
                        }
                        else
                        {
                            ImGui::TextUnformatted(_T("Pending"));
                        }
                        ImGui::TableSetColumnIndex(3);
                        ImGui::Text("%s", errorMessage.c_str());
                    }
                }
                ImGui::EndTable();
            }
        }

        ImGui::End();
    }

} // namespace Application
