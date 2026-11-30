// Batch format conversion mode — ImGui panel only.
//
// The worker, file scanning and conversion core live in image_job.cpp. This
// file never touches the conversion pipeline directly.

#include "batch_convert.h"

#include "imgui.h"

#include "app.h"
#include "file_dialog_utils.h"
#include "i18n.h"

#include "imageformat.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <cstdio>
#include <cstring>
#include <mutex>

namespace Application
{
    BatchContext* CreateBatchContext(const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats)
    {
        BatchContext* batchCtx = new BatchContext();
        batchCtx->supportedFormats = supportedFormats;
        batchCtx->writableFormats = writableFormats;

        int inIdx = Format::GetFormatIndexIn(batchCtx->supportedFormats,
            batchCtx->job.settings.inputFormat);
        if (inIdx < 0)
        {
            inIdx = 0;
            if (!batchCtx->supportedFormats.empty())
                batchCtx->job.settings.inputFormat =
                batchCtx->supportedFormats[0];
        }
        batchCtx->lastInIdx = inIdx;
        batchCtx->curInIdx = inIdx;

        int outIdx = Format::GetFormatIndexIn(batchCtx->writableFormats,
            batchCtx->job.settings.outputFormat);
        if (outIdx < 0)
        {
            outIdx = 0;
            if (!batchCtx->writableFormats.empty())
                batchCtx->job.settings.outputFormat =
                batchCtx->writableFormats[0];
        }
        batchCtx->lastOutIdx = outIdx;
        batchCtx->curOutIdx = outIdx;
        batchCtx->inScope = FormatScopeForFormat(
            batchCtx->job.settings.inputFormat);
        batchCtx->outScope = FormatScopeForFormat(
            batchCtx->job.settings.outputFormat);
        return batchCtx;
    }

    void DestroyBatchContext(BatchContext*& batchCtx)
    {
        if (!batchCtx)
            return;
        // Cancel any running batch conversion and wait for the worker.
        batchCtx->job.Cancel();
        batchCtx->job.Join();
        delete batchCtx;
        batchCtx = nullptr;
    }

    // ========================================================================
    // Batch Conversion UI
    // ========================================================================
    void RenderBatchConvertWindow(BatchContext* batchCtx)
    {
        BatchConvertJob& job = batchCtx->job;

        // Output dropdown lists only writable formats; input stays readable.
        std::vector<int> fmtItems = batchCtx->writableFormats;
        bool running = job.progress.running.load();
        ImVec2 viewportSize = ImGui::GetMainViewport()->Size;
        float menuBarHeight = ImGui::GetFrameHeight();
        ImGui::SetNextWindowPos(ImVec2(0, menuBarHeight), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(viewportSize.x, viewportSize.y - menuBarHeight), ImGuiCond_Always);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoMove
            | ImGuiWindowFlags_NoCollapse
            | ImGuiWindowFlags_NoSavedSettings;
        char winBuf[64];
        snprintf(winBuf, sizeof(winBuf), "%s##batchConvert", _T("Batch Image Convert"));
        if (!ImGui::Begin(winBuf, nullptr, flags))
        {
            ImGui::End();
            return;
        }

#define RENDER_INPUT_UI(batchInputDir) do{ \
                    ImGui::TextUnformatted(_T("Input Directory"));\
                    ImGui::SameLine();\
                    char inputDirBuf[512] = {};\
                    strncpy(inputDirBuf, batchInputDir.c_str(), sizeof(inputDirBuf) - 1);\
                    ImGui::PushItemWidth(400);\
                    if (ImGui::InputText("##inputDir", inputDirBuf, sizeof(inputDirBuf),\
                                        ImGuiInputTextFlags_EnterReturnsTrue))\
                        batchInputDir = inputDirBuf;\
                    ImGui::PopItemWidth();\
                    ImGui::SameLine();\
                    if (ImGui::Button(_T("Browse##input")))\
                    {\
                        IGFD::FileDialogConfig config;\
                        config.path = batchInputDir.empty() ? "." : batchInputDir;\
                        ImGuiFileDialog::Instance()->OpenDialog("BatchInputDirDlgKey",\
                                                                _T("Choose Directory"), nullptr, config);\
                    }\
            }while(0);
        //////////////////////////////////////////////////////////////
        // ---- Format Settings (tab-based) ----
        ImGui::SeparatorText(_T("Src Settings"));
        {
            if (ImGui::BeginTabBar("##formatTabs"))
            {
                // JPEG
                if (ImGui::BeginTabItem(_T("JPEG")))
                {
                    job.settings.inputFormat = Format::IMAGE_FORMAT_JPEG;
                    RENDER_INPUT_UI(job.inputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of jpeg "));
                    ImGui::EndTabItem();
                }
                // PNG
                if (ImGui::BeginTabItem(_T("PNG")))
                {
                    job.settings.inputFormat = Format::IMAGE_FORMAT_PNG;
                    RENDER_INPUT_UI(job.inputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of png "));
                    ImGui::EndTabItem();
                }
                // TIFF
                if (ImGui::BeginTabItem(_T("TIFF")))
                {
                    job.settings.inputFormat = Format::IMAGE_FORMAT_TIFF;
                    RENDER_INPUT_UI(job.inputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of tiff "));
                    ImGui::EndTabItem();
                }
                // WebP
                if (ImGui::BeginTabItem(_T("WebP")))
                {
                    job.settings.inputFormat = Format::IMAGE_FORMAT_WEBP;
                    RENDER_INPUT_UI(job.inputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of webp "));
                    ImGui::EndTabItem();
                }
                // YUV
                if (ImGui::BeginTabItem(_T("YUV/RGB")))
                {
                    RENDER_INPUT_UI(job.inputDir)
                    ImGui::SameLine();
                    char wStr[128] = "";
                    char wHint[128] = "";
                    char hStr[128] = "";
                    char hHint[128] = "";
                    sprintf(wHint, "%d", job.settings.inputWidth);
                    sprintf(hHint, "%d", job.settings.inputHeight);
                    ImGui::PushItemWidth(100);
                    ImGui::InputTextWithHint(_T("width"), wHint, wStr, IM_COUNTOF(wStr), ImGuiInputTextFlags_EnterReturnsTrue);
                    if (ImGui::IsItemDeactivatedAfterEdit() && strlen(wStr))
                    {
                        job.settings.inputWidth = atoi(wStr);
                    }
                    ImGui::PopItemWidth();
                    ImGui::SameLine();
                    ImGui::PushItemWidth(100);
                    ImGui::InputTextWithHint(_T("height"), hHint, hStr, IM_COUNTOF(hStr), ImGuiInputTextFlags_EnterReturnsTrue);
                    if (ImGui::IsItemDeactivatedAfterEdit() && strlen(hStr))
                    {
                        job.settings.inputHeight = atoi(hStr);
                    }
                    ImGui::PopItemWidth();
                    ImGui::SameLine();
                    ImGuiComboFlags comboFlags = 0;
                    comboFlags &= ~(ImGuiComboFlags_HeightMask_ & ~ImGuiComboFlags_HeightRegular);
                    std::vector<int> items = batchCtx->supportedFormats;
                    const int currentInFormat = items[batchCtx->lastInIdx];
                    RenderFormatScopeCombo("##batchInScope", &batchCtx->inScope,
                        items, currentInFormat, 96.0f);
                    std::vector<int> scopeItems = BuildScopeFormatList(items,
                        batchCtx->inScope, currentInFormat);
                    // Pass in the preview value visible before opening the combo (it could technically be different contents or not pulled from items[])
                    std::string comboPreviewValue = Format::MapFormatToString(currentInFormat)
                        + FormatCapabilitySuffix(currentInFormat);
                    ImGui::SameLine();
                    ImGui::PushItemWidth(100);
                    if (ImGui::BeginCombo(_T("format"), comboPreviewValue.c_str(), comboFlags))
                    {
                        for (int n = 0; n < (int)scopeItems.size(); n++)
                        {
                            const bool is_selected =
                                (items[batchCtx->curInIdx] == scopeItems[n]);
                            std::string str = Format::MapFormatToString(scopeItems[n])
                                + FormatCapabilitySuffix(scopeItems[n]);
                            if (ImGui::Selectable(str.c_str(), is_selected))
                            {
                                batchCtx->curInIdx = Format::GetFormatIndexIn(
                                    items, scopeItems[n]);
                            }
                            // Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
                            if (is_selected)
                            {
                                ImGui::SetItemDefaultFocus();
                            }
                        }
                        if (batchCtx->lastInIdx != batchCtx->curInIdx)
                        {
                            job.settings.inputFormat = items[batchCtx->curInIdx];
                        }
                        batchCtx->lastInIdx = batchCtx->curInIdx;
                        ImGui::EndCombo();
                    }
                    ImGui::PopItemWidth();
                    ImGui::SameLine(); HelpMarker(
                        _T("image width/height/format here\n"));
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        // ----Open Input File dialog handling ----
        if (ImGuiFileDialog::Instance()->IsOpened("BatchInputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("BatchInputDirDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
                job.inputDir = ImGuiFileDialog::Instance()->GetCurrentPath();
            ImGuiFileDialog::Instance()->Close();
        }
        //////////////////////////////////////////////////////////////
        // ---- Output section ----
        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, job.outputDir.c_str(), sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(400);
        if (ImGui::InputText("##outputDir", outputDirBuf, sizeof(outputDirBuf),
            ImGuiInputTextFlags_EnterReturnsTrue))
            job.outputDir = outputDirBuf;
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##output")))
        {
            IGFD::FileDialogConfig config;
            config.path = job.outputDir.empty() ? "." : job.outputDir;
            ImGuiFileDialog::Instance()->OpenDialog("BatchOutputDirDlgKey",
                _T("Choose Directory"), nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->IsOpened("BatchOutputDirDlgKey"))
            ImGui::SetNextWindowSize(Application::FileDialogDefaultSize(),
                ImGuiCond_FirstUseEver);
        if (ImGuiFileDialog::Instance()->Display("BatchOutputDirDlgKey",
                ImGuiWindowFlags_NoCollapse, Application::FileDialogMinSize()))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
                job.outputDir = ImGuiFileDialog::Instance()->GetCurrentPath();
            ImGuiFileDialog::Instance()->Close();
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Output Format"));
        ImGui::SameLine();
        const int currentOutFormat = fmtItems[batchCtx->lastOutIdx];
        RenderFormatScopeCombo("##batchOutScope", &batchCtx->outScope,
            fmtItems, currentOutFormat, 96.0f);
        std::vector<int> outScopeItems = BuildScopeFormatList(fmtItems,
            batchCtx->outScope, currentOutFormat);
        ImGui::SameLine();
        std::string previewOutFmt = Format::MapFormatToString(currentOutFormat)
            + FormatCapabilitySuffix(currentOutFormat);
        ImGui::PushItemWidth(200);
        ImGuiComboFlags comboFlags = 0;
        if (ImGui::BeginCombo("##outFormat", previewOutFmt.c_str(), comboFlags))
        {
            for (int n = 0; n < (int)outScopeItems.size(); n++)
            {
                bool sel = (fmtItems[batchCtx->curOutIdx] == outScopeItems[n]);
                std::string s = Format::MapFormatToString(outScopeItems[n])
                    + FormatCapabilitySuffix(outScopeItems[n]);
                if (ImGui::Selectable(s.c_str(), sel))
                {
                    batchCtx->curOutIdx = Format::GetFormatIndexIn(
                        fmtItems, outScopeItems[n]);
                }
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        if (batchCtx->lastOutIdx != batchCtx->curOutIdx)
        {
            job.settings.outputFormat = fmtItems[batchCtx->curOutIdx];
        }
        batchCtx->lastOutIdx = batchCtx->curOutIdx;
        ImGui::PopItemWidth();

        // ---- Scan files ----
        ImGui::SeparatorText(_T("Dir Operation"));
        if (running)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Scan Files"), ImVec2(200, 0)))
        {
            job.ScanFiles();
        }
        if (running)
            ImGui::EndDisabled();
        ImGui::SameLine();
        if (running)
            ImGui::BeginDisabled();
        if (ImGui::Button(_T("Start Convert"), ImVec2(200, 0)))
        {
            job.Start();
        }
        if (running)
            ImGui::EndDisabled();
        // ---- Conversion controls ----
        if (running)
        {
            ImGui::SameLine();
            if (ImGui::Button(_T("Cancel"), ImVec2(200, 0)))
            {
                job.Cancel();
                job.Join();
            }
        }
        ImGui::SeparatorText(_T("Transfer Result"));
        // When using ScrollX or ScrollY we need to specify a size for our table container!
        // Otherwise by default the table will fit all available space, like a BeginChild() call.
        if (!job.items.empty())
        {
            float textBaseHeight = ImGui::GetTextLineHeight();
            ImVec2 outerSize = ImVec2(0.0f, textBaseHeight * 8);
            static ImGuiTableFlags tableFlags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersV | ImGuiTableFlags_Resizable |
                ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable;
            int fileCnt = (int)job.items.size();
            if (ImGui::BeginTable("processTable", 3, tableFlags, outerSize))
            {
                ImGui::TableSetupScrollFreeze(0, 1); // Make top row always visible
                ImGui::TableSetupColumn("Src", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Dst", ImGuiTableColumnFlags_None);
                ImGui::TableSetupColumn("Result", ImGuiTableColumnFlags_None);
                ImGui::TableHeadersRow();
                // Use clipper for large vertical lists
                ImGuiListClipper clipper;
                clipper.Begin(fileCnt);
                while (clipper.Step())
                {
                    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++)
                    {
                        int proStatus = BATCH_STATUS_NONE;
                        {
                            std::lock_guard<std::mutex> lock(
                                job.progress.resultMutex);
                            proStatus = job.items[row].proStatus;
                        }

                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::Text("%s", job.items[row].inFile.c_str());
                        ImGui::TableSetColumnIndex(1);
                        ImGui::Text("%s", job.items[row].outFile.c_str());
                        ImGui::TableSetColumnIndex(2);
                        if (proStatus == BATCH_STATUS_SUCCESS)
                            ImGui::TextColored(ImVec4(0.45f, 0.9f, 0.45f, 1.0f),
                                "%s", _T("Success"));
                        else if (proStatus == BATCH_STATUS_FAILED)
                            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                                "%s", _T("Failed"));
                        else
                            ImGui::TextUnformatted(_T("Pending"));
                    }
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

} // namespace Application
