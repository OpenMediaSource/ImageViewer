// Batch image scaling mode — ImGui panel only.
//
// File scanning, scaling and the worker live in image_job.cpp. This file never
// touches the image pipeline directly.

#include "batch_scale.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "imageplugin_client.h"
#include "imageformat.h"
#include "scale_job.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace Application
{
    BatchScaleContext* CreateBatchScaleContext(
        const std::vector<int>& supportedFormats)
    {
        BatchScaleContext* batchCtx = new BatchScaleContext();
        batchCtx->supportedFormats = supportedFormats;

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

    void DestroyBatchScaleContext(BatchScaleContext*& batchCtx)
    {
        if (!batchCtx)
            return;
        batchCtx->job.Cancel();
        batchCtx->job.Join();
        delete batchCtx;
        batchCtx = nullptr;
    }

    void RenderBatchScaleWindow(BatchScaleContext* batchCtx)
    {
        BatchScaleJob& job = batchCtx->job;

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
        snprintf(windowLabel, sizeof(windowLabel), "%s##batchScale",
            _T("Batch Image Scale"));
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
            if (ImGui::InputText("##batchScaleInputDir", inputDirBuf,
                sizeof(inputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
            {
                job.inputDir = inputDirBuf;
            }
            ImGui::PopItemWidth();
            ImGui::SameLine();
            if (ImGui::Button(_T("Browse##batchScaleInput")))
            {
                IGFD::FileDialogConfig config;
                config.path = job.inputDir.empty()
                    ? "." : job.inputDir;
                ImGuiFileDialog::Instance()->OpenDialog(
                    "BatchScaleInputDirDlgKey", _T("Choose Directory"),
                    nullptr, config);
            }
        };

        // ---- Source settings ----
        ImGui::SeparatorText(_T("Src Settings"));
        if (ImGui::BeginTabBar("##batchScaleFormatTabs"))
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
                ImGui::InputInt("##batchScaleRawWidth", &job.settings.inputWidth);
                ImGui::PopItemWidth();
                job.settings.inputWidth = std::max(1, std::min(
                    job.settings.inputWidth, kMaxScaleDimension));

                ImGui::SameLine();
                ImGui::TextUnformatted(_T("Height"));
                ImGui::SameLine();
                ImGui::PushItemWidth(100);
                ImGui::InputInt("##batchScaleRawHeight", &job.settings.inputHeight);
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
                    RenderFormatScopeCombo("##batchScaleRawScope",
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
                    if (ImGui::BeginCombo("##batchScaleRawFormat",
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

        if (ImGuiFileDialog::Instance()->IsOpened("BatchScaleInputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("BatchScaleInputDirDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                job.inputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }

        // ---- Scale settings ----
        ImGui::SeparatorText(_T("Scale Settings"));
        ImGui::TextUnformatted(_T("Factor"));
        ImGui::SameLine();
        const char* factorLabels[kScaleFactorCount] = {};
        for (int i = 0; i < kScaleFactorCount; ++i)
            factorLabels[i] = kScaleFactors[i].label;
        ImGui::PushItemWidth(140);
        if (ImGui::Combo("##batchScaleFactor", &batchCtx->scaleFactorIndex,
            factorLabels, kScaleFactorCount))
        {
            const ScaleFactor& factor =
                kScaleFactors[batchCtx->scaleFactorIndex];
            job.settings.factorNum = factor.num;
            job.settings.factorDen = factor.den;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        HelpMarker(_T("Images are scaled by the selected factor; "
            "aspect ratio is preserved."));

        const char* interpolationItems[] = {
            _T("Nearest"), _T("Bilinear"), _T("Bicubic")
        };
        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Interpolation"));
        ImGui::SameLine();
        ImGui::PushItemWidth(140);
        ImGui::Combo("##batchScaleInterpolation", &job.settings.interpolation,
            interpolationItems, IM_COUNTOF(interpolationItems));
        ImGui::PopItemWidth();

        // Anime4K only replaces bicubic on 2x/4x upscales; the checkbox and the
        // preset are therefore disabled for the downscale factors and when the
        // plugin is not usable.
        const bool upscaleFactor = job.settings.factorDen == 1 &&
            (job.settings.factorNum == 2 || job.settings.factorNum == 4);
        Plugins::ImagePluginClient& scalePlugin =
            Plugins::GetImagePluginClient();
        const bool anime4kReady = scalePlugin.Available() &&
            scalePlugin.HasOp(IVP_OP_SCALE);
        ImGui::SameLine();
        ImGui::BeginDisabled(!upscaleFactor);
        ImGui::Checkbox(_T("Use GPU (Anime4K)"), &job.settings.useGpu);
        ImGui::SameLine();
        int presetIndex = ScalePresetIndex(job.settings.preset);
        ImGui::PushItemWidth(110);
        if (ImGui::Combo("##batchScalePreset", &presetIndex,
            kScalePresetNames, kScalePresetCount))
        {
            job.settings.preset = kScalePresetNames[presetIndex];
        }
        ImGui::PopItemWidth();
        ImGui::EndDisabled();
        if (upscaleFactor && !anime4kReady)
        {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                _T("Anime4K is not available"));
        }

        // Tail switch of the pipeline. Scaling decides the size; this optional
        // plugin pass then cleans up the target-size image (denoise and/or
        // sharpen) before it is written, so one batch run can upscale and
        // restore in a single step.
        Plugins::ImagePluginClient& postPlugin =
            Plugins::GetImagePluginClient();
        const bool postReady = postPlugin.Available() &&
            postPlugin.HasOp(IVP_OP_POSTPROCESS);
        ImGui::TextUnformatted(_T("Post-process"));
        ImGui::SameLine();
        ImGui::Checkbox(_T("After scaling"), &job.settings.postEnabled);
        {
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
            auto FindStage = [](const int* codes, int count, int value) {
                for (int i = 0; i < count; ++i)
                {
                    if (codes[i] == value)
                        return i;
                }
                return 0;
            };
            ImGui::BeginDisabled(!job.settings.postEnabled);
            ImGui::TextUnformatted(_T("Denoise"));
            ImGui::SameLine();
            ImGui::PushItemWidth(150);
            int denoiseIdx = FindStage(denoiseCodes, IM_COUNTOF(denoiseCodes),
                job.settings.postDenoise);
            if (ImGui::Combo("##batchScalePostDenoise", &denoiseIdx,
                denoiseItems, IM_COUNTOF(denoiseItems)))
            {
                job.settings.postDenoise = denoiseCodes[denoiseIdx];
            }
            ImGui::PopItemWidth();
            ImGui::SameLine();
            ImGui::TextUnformatted(_T("Sharpen"));
            ImGui::SameLine();
            ImGui::PushItemWidth(150);
            int sharpenIdx = FindStage(sharpenCodes, IM_COUNTOF(sharpenCodes),
                job.settings.postSharpen);
            if (ImGui::Combo("##batchScalePostSharpen", &sharpenIdx,
                sharpenItems, IM_COUNTOF(sharpenItems)))
            {
                job.settings.postSharpen = sharpenCodes[sharpenIdx];
            }
            ImGui::PopItemWidth();
            ImGui::EndDisabled();
        }
        if (job.settings.postEnabled && !postReady)
        {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                _T("Post-process requires the imagegl plugin"));
        }

        // ---- Output settings ----
        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, job.outputDir.c_str(),
            sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(400);
        if (ImGui::InputText("##batchScaleOutputDir", outputDirBuf,
            sizeof(outputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.outputDir = outputDirBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##batchScaleOutput")))
        {
            IGFD::FileDialogConfig config;
            config.path = job.outputDir.empty()
                ? "." : job.outputDir;
            ImGuiFileDialog::Instance()->OpenDialog(
                "BatchScaleOutputDirDlgKey", _T("Choose Directory"),
                nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("BatchScaleOutputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("BatchScaleOutputDirDlgKey",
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
            kScaledSuffix);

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

        const bool factorValid = IsScaleFactorValid(job.settings);
        const bool canStart = job.CanStart();
        const bool startDisabled = running || !canStart;
        if (startDisabled)
            ImGui::BeginDisabled();
        ImGui::SameLine();
        if (ImGui::Button(_T("Start Scale"), ImVec2(200, 0)) && canStart)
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

        if (!factorValid)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                "%s", _T("Invalid scale factor"));
        }
        else if (job.scanSignature.empty())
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
        ImGui::SeparatorText(_T("Scale Result"));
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
            if (ImGui::BeginTable("##batchScaleProcessTable", 4,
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
