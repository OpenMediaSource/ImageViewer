#include "batch_watermark.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "imageplugin_client.h"
#include "imageformat.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace Application
{
    namespace
    {
        int FilterPrintableAscii(ImGuiInputTextCallbackData* data)
        {
            return (data->EventChar < 0x20 || data->EventChar > 0x7e)
                ? 1 : 0;
        }

        bool IsWritableNormalFormat(int format)
        {
            return Format::IsNormalFormat(format) &&
                Format::IsFormatWritable(format);
        }
    } // namespace

    BatchWatermarkContext* CreateBatchWatermarkContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats,
        const std::string& defaultInputDir)
    {
        BatchWatermarkContext* batchCtx = new BatchWatermarkContext();
        batchCtx->supportedFormats = supportedFormats;
        batchCtx->job.supportedFormats = supportedFormats;
        for (int format : writableFormats)
        {
            if (IsWritableNormalFormat(format))
                batchCtx->writableFormats.push_back(format);
        }
        if (!defaultInputDir.empty())
            batchCtx->job.inputDir = defaultInputDir;

        strncpy(batchCtx->textBuf, batchCtx->job.settings.text.c_str(),
            sizeof(batchCtx->textBuf) - 1);

        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        batchCtx->pluginWatermarkAvailable =
            client.Initialize() && client.HasOp(IVP_OP_WATERMARK);
        if (!batchCtx->pluginWatermarkAvailable)
            batchCtx->availabilityMessage = _T("CPU watermark fallback active.");
        return batchCtx;
    }

    void DestroyBatchWatermarkContext(BatchWatermarkContext*& batchCtx)
    {
        if (!batchCtx)
            return;
        batchCtx->job.Cancel();
        batchCtx->job.Join();
        delete batchCtx;
        batchCtx = nullptr;
    }

    void RenderBatchWatermarkWindow(BatchWatermarkContext* batchCtx)
    {
        BatchWatermarkJob& job = batchCtx->job;
        BatchWatermarkSettings& settings = job.settings;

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
        snprintf(windowLabel, sizeof(windowLabel), "%s##batchWatermark",
            _T("Batch Image Watermark"));
        if (!ImGui::Begin(windowLabel, nullptr, flags))
        {
            ImGui::End();
            return;
        }

        ImGui::SeparatorText(_T("Src Settings"));
        ImGui::TextUnformatted(_T("Input Directory"));
        ImGui::SameLine();
        char inputDirBuf[512] = {};
        strncpy(inputDirBuf, job.inputDir.c_str(),
            sizeof(inputDirBuf) - 1);
        ImGui::PushItemWidth(400);
        if (ImGui::InputText("##batchWatermarkInputDir", inputDirBuf,
            sizeof(inputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.inputDir = inputDirBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##batchWatermarkInput")))
        {
            IGFD::FileDialogConfig config;
            config.path = job.inputDir.empty() ? "." : job.inputDir;
            ImGuiFileDialog::Instance()->OpenDialog(
                "BatchWatermarkInputDirDlgKey", _T("Choose Directory"),
                nullptr, config);
        }
        ImGui::SameLine();
        HelpMarker(_T("Scans all supported image files in this directory"));
        if (ImGuiFileDialog::Instance()->IsOpened(
            "BatchWatermarkInputDirDlgKey"))
        {
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        }
        if (ImGuiFileDialog::Instance()->Display(
                "BatchWatermarkInputDirDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                job.inputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::SeparatorText(_T("Watermark Settings"));
        ImGui::TextUnformatted(_T("Watermark Text"));
        ImGui::SameLine();
        ImGui::PushItemWidth(400);
        ImGui::InputText("##batchWatermarkText", batchCtx->textBuf,
            sizeof(batchCtx->textBuf),
            ImGuiInputTextFlags_CallbackCharFilter,
            FilterPrintableAscii);
        ImGui::PopItemWidth();
        settings.text = batchCtx->textBuf;
        ImGui::SameLine();
        HelpMarker(_T("Printable ASCII only; lowercase renders as uppercase."));

        const bool pluginAvailable = batchCtx->pluginWatermarkAvailable;
        ImGui::TextUnformatted(_T("Font Pixel Height"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        if (!pluginAvailable)
            ImGui::BeginDisabled();
        ImGui::SliderInt("##batchWatermarkFontHeight",
            &settings.fontPixelHeight, 8, 512);
        if (!pluginAvailable)
            ImGui::EndDisabled();
        ImGui::PopItemWidth();
        if (!pluginAvailable)
        {
            ImGui::SameLine();
            ImGui::TextDisabled(
                "%s", _T("CPU mode uses Height Ratio for text size."));
        }

        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Color"));
        ImGui::SameLine();
        ImGui::ColorEdit3("##batchWatermarkColor", settings.color);

        ImGui::TextUnformatted(_T("Opacity"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        ImGui::SliderFloat("##batchWatermarkOpacity", &settings.opacity,
            0.01f, 1.0f, "%.2f");
        ImGui::PopItemWidth();

        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Height Ratio"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        ImGui::SliderFloat("##batchWatermarkHeight", &settings.height,
            0.01f, 1.0f, "%.2f");
        ImGui::PopItemWidth();

        ImGui::TextUnformatted(_T("Center X"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        ImGui::SliderFloat("##batchWatermarkCenterX", &settings.centerX,
            0.0f, 1.0f, "%.2f");
        ImGui::PopItemWidth();

        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Center Y"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        ImGui::SliderFloat("##batchWatermarkCenterY", &settings.centerY,
            0.0f, 1.0f, "%.2f");
        ImGui::PopItemWidth();

        ImGui::TextUnformatted(_T("Rotation"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        ImGui::SliderFloat("##batchWatermarkRotation",
            &settings.rotationDegrees, -180.0f, 180.0f, "%.1f");
        ImGui::PopItemWidth();

        ImGui::SameLine();
        bool tile = settings.tile != 0;
        if (ImGui::Checkbox(_T("Tile"), &tile))
            settings.tile = tile ? 1 : 0;
        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Tile Spacing"));
        ImGui::SameLine();
        ImGui::PushItemWidth(180);
        if (!tile)
            ImGui::BeginDisabled();
        ImGui::SliderFloat("##batchWatermarkTileSpacing",
            &settings.tileSpacing, 0.0f, 2.0f, "%.2f");
        if (!tile)
            ImGui::EndDisabled();
        ImGui::PopItemWidth();

        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, job.outputDir.c_str(),
            sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(400);
        if (ImGui::InputText("##batchWatermarkOutputDir", outputDirBuf,
            sizeof(outputDirBuf), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            job.outputDir = outputDirBuf;
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##batchWatermarkOutput")))
        {
            IGFD::FileDialogConfig config;
            config.path = job.outputDir.empty() ? "." : job.outputDir;
            ImGuiFileDialog::Instance()->OpenDialog(
                "BatchWatermarkOutputDirDlgKey", _T("Choose Directory"),
                nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened(
            "BatchWatermarkOutputDirDlgKey"))
        {
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        }
        if (ImGuiFileDialog::Instance()->Display(
                "BatchWatermarkOutputDirDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
            {
                job.outputDir =
                    ImGuiFileDialog::Instance()->GetCurrentPath();
            }
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::TextUnformatted(_T("Output Format"));
        ImGui::SameLine();
        const bool sameAsSource = settings.outputFormat == 0;
        const std::string formatPreview = sameAsSource
            ? std::string(_T("Same as source"))
            : Format::MapFormatToString(settings.outputFormat);
        ImGui::PushItemWidth(180);
        if (ImGui::BeginCombo("##batchWatermarkOutputFormat",
            formatPreview.c_str()))
        {
            if (ImGui::Selectable(_T("Same as source"), sameAsSource))
                settings.outputFormat = 0;
            if (sameAsSource)
                ImGui::SetItemDefaultFocus();
            for (int i = 0;
                i < static_cast<int>(batchCtx->writableFormats.size()); ++i)
            {
                const int format = batchCtx->writableFormats[i];
                const bool selected = settings.outputFormat == format;
                const std::string label =
                    Format::MapFormatToString(format);
                if (ImGui::Selectable(label.c_str(), selected))
                    settings.outputFormat = format;
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::PopItemWidth();
        ImGui::SameLine();
        ImGui::Text(_T("Naming: <name>%s.<extension>"),
            kWatermarkedSuffix);

        ImGui::SeparatorText(_T("Dir Operation"));
        if (running)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Scan Files"), ImVec2(200, 0)) && !running)
            job.ScanFiles();
        if (running)
            ImGui::EndDisabled();

        std::string validationError;
        const bool settingsValid =
            ValidateWatermarkSettings(settings, validationError);
        const bool canStart = settingsValid && job.CanStart();
        if (running || !canStart)
            ImGui::BeginDisabled();
        ImGui::SameLine();
        if (ImGui::Button(_T("Start Watermark"), ImVec2(200, 0)) && canStart)
            job.Start();
        if (running || !canStart)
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

        if (!batchCtx->pluginWatermarkAvailable)
        {
            ImGui::TextColored(ImVec4(0.85f, 0.85f, 0.35f, 1.0f),
                "%s", batchCtx->availabilityMessage.c_str());
        }
        else if (!settingsValid)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                "%s", validationError.c_str());
        }
        else if (!job.jobError.empty())
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                "%s", job.jobError.c_str());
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

        ImGui::SeparatorText(_T("Watermark Result"));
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
            if (ImGui::BeginTable("##batchWatermarkProcessTable", 4,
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
                        std::string inFile;
                        std::string outFile;
                        std::string errorMessage;
                        {
                            std::lock_guard<std::mutex> lock(
                                job.progress.resultMutex);
                            proStatus = job.items[row].proStatus;
                            inFile = job.items[row].inFile;
                            outFile = job.items[row].outFile;
                            errorMessage = job.items[row].errorMessage;
                        }

                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::Text("%s", inFile.c_str());
                        ImGui::TableSetColumnIndex(1);
                        ImGui::Text("%s", outFile.c_str());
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
