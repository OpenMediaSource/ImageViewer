// Batch format conversion mode — worker and ImGui panel.
//
// The conversion itself reuses the shared read/convert/write core from
// image_loader.cpp, so batch output is produced by exactly the same path as
// the per-image "Image Trans" action.

#include "batch_convert.h"

#include "app.h"
#include "i18n.h"
#include "image_loader.h"

#include "image.h"
#include "imageformat.h"
#include "imageutils.h"
#include "imagedefines.h"
#include "log.h"

#include "imGuiFileDialog/ImGuiFileDialog.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace Application
{
    // ========================================================================
    // Batch Conversion Mode — thread procedure
    // ========================================================================
    static void BatchConvertThreadProc(BatchContext* batchCtx)
    {
        int outFormat = batchCtx->batchOutputFormat;
        int inFormat = batchCtx->batchInputFormat;
        LOGI("batch convert start: %zu files, format %d -> %d",
            batchCtx->batchProStatus.size(), inFormat, outFormat);
        for (size_t i = 0; i < batchCtx->batchProStatus.size(); i++)
        {
            if (!batchCtx->batchRunning.load())
                break; // cancelled
            BatchContext::BatchProStatus& status = batchCtx->batchProStatus[i];
            const std::string inPath = status.inFile;
            const std::string outPath = status.outFile;
            int& result = status.proStatus;

            // Shared per-file conversion core — the same read/convert/write
            // path the image open flow uses.
            int errorCode = IMAGE_ERROR_OK;
            std::string errorMessage;
            Image::Mat src = ReadSourceImage(inPath, inFormat,
                batchCtx->batchInputWidth, batchCtx->batchInputHeight, 0,
                errorCode, errorMessage);
            Image::Mat out;
            if (!src.Empty())
                out = ConvertImageMat(src, outFormat, errorCode, errorMessage);
            if (!out.Empty() &&
                WriteImageFile(outPath, out, outFormat, errorCode, errorMessage))
            {
                result = BATCH_PRO_STATUS_SUCCESS;
                batchCtx->batchSuccessCount++;
            }
            else
            {
                result = BATCH_PRO_STATUS_FAILED;
                batchCtx->batchFailCount++;
                LOGE("batch convert failed: %s -> %s (%s)",
                    inPath.c_str(), outPath.c_str(), errorMessage.c_str());
            }
        }
        batchCtx->batchRunning = false;
        LOGI("batch convert done: %d ok, %d failed",
            batchCtx->batchSuccessCount, batchCtx->batchFailCount);
    }

    BatchContext* CreateBatchContext(const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats)
    {
        BatchContext* batchCtx = new BatchContext();
        batchCtx->supportedFormats = supportedFormats;
        batchCtx->writableFormats = writableFormats;

        int inIdx = Format::GetFormatIndexIn(batchCtx->supportedFormats,
            batchCtx->batchInputFormat);
        if (inIdx < 0)
        {
            inIdx = 0;
            if (!batchCtx->supportedFormats.empty())
                batchCtx->batchInputFormat = batchCtx->supportedFormats[0];
        }
        batchCtx->lastInIdx = inIdx;
        batchCtx->curInIdx = inIdx;

        int outIdx = Format::GetFormatIndexIn(batchCtx->writableFormats,
            batchCtx->batchOutputFormat);
        if (outIdx < 0)
        {
            outIdx = 0;
            if (!batchCtx->writableFormats.empty())
                batchCtx->batchOutputFormat = batchCtx->writableFormats[0];
        }
        batchCtx->lastOutIdx = outIdx;
        batchCtx->curOutIdx = outIdx;
        return batchCtx;
    }

    void DestroyBatchContext(BatchContext*& batchCtx)
    {
        if (!batchCtx)
            return;
        // Cancel any running batch conversion and wait for the worker.
        batchCtx->batchRunning = false;
        if (batchCtx->batchThread.joinable())
            batchCtx->batchThread.join();
        delete batchCtx;
        batchCtx = nullptr;
    }

    // ========================================================================
    // Batch Conversion UI
    // ========================================================================
    void RenderBatchConvertWindow(BatchContext* batchCtx)
    {
        // Output dropdown lists only writable formats; input stays readable.
        std::vector<int> fmtItems = batchCtx->writableFormats;
        bool running = batchCtx->batchRunning.load();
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
                    batchCtx->batchInputFormat = Format::IMAGE_FORMAT_JPEG;
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of jpeg "));
                    ImGui::EndTabItem();
                }
                // PNG
                if (ImGui::BeginTabItem(_T("PNG")))
                {
                    batchCtx->batchInputFormat = Format::IMAGE_FORMAT_PNG;
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of png "));
                    ImGui::EndTabItem();
                }
                // TIFF
                if (ImGui::BeginTabItem(_T("TIFF")))
                {
                    batchCtx->batchInputFormat = Format::IMAGE_FORMAT_TIFF;
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of tiff "));
                    ImGui::EndTabItem();
                }
                // WebP
                if (ImGui::BeginTabItem(_T("WebP")))
                {
                    batchCtx->batchInputFormat = Format::IMAGE_FORMAT_WEBP;
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                        ImGui::SameLine(); HelpMarker(_T("ensure dir contain all files with format of webp "));
                    ImGui::EndTabItem();
                }
                // YUV
                if (ImGui::BeginTabItem(_T("YUV/RGB")))
                {
                    RENDER_INPUT_UI(batchCtx->batchInputDir)
                    ImGui::SameLine();
                    char wStr[128] = "";
                    char wHint[128] = "";
                    char hStr[128] = "";
                    char hHint[128] = "";
                    sprintf(wHint, "%d", batchCtx->batchInputWidth);
                    sprintf(hHint, "%d", batchCtx->batchInputHeight);
                    ImGui::PushItemWidth(100);
                    ImGui::InputTextWithHint(_T("width"), wHint, wStr, IM_COUNTOF(wStr), ImGuiInputTextFlags_EnterReturnsTrue);
                    if (ImGui::IsItemDeactivatedAfterEdit() && strlen(wStr))
                    {
                        batchCtx->batchInputWidth = atoi(wStr);
                    }
                    ImGui::PopItemWidth();
                    ImGui::SameLine();
                    ImGui::PushItemWidth(100);
                    ImGui::InputTextWithHint(_T("height"), hHint, hStr, IM_COUNTOF(hStr), ImGuiInputTextFlags_EnterReturnsTrue);
                    if (ImGui::IsItemDeactivatedAfterEdit() && strlen(hStr))
                    {
                        batchCtx->batchInputHeight = atoi(hStr);
                    }
                    ImGui::PopItemWidth();
                    ImGui::SameLine();
                    ImGuiComboFlags flags = 0;
                    flags &= ~(ImGuiComboFlags_HeightMask_ & ~ImGuiComboFlags_HeightRegular);
                    std::vector<int> items = batchCtx->supportedFormats;
                    // Pass in the preview value visible before opening the combo (it could technically be different contents or not pulled from items[])
                    std::string comboPreviewValue = Format::MapFormatToString(items[batchCtx->lastInIdx])
                        + FormatCapabilitySuffix(items[batchCtx->lastInIdx]);
                    ImGui::PushItemWidth(100);
                    if (ImGui::BeginCombo(_T("format"), comboPreviewValue.c_str(), flags))
                    {
                        for (int n = 0; n < items.size(); n++)
                        {
                            const bool is_selected = (batchCtx->curInIdx == n);
                            std::string str = Format::MapFormatToString(items[n])
                                + FormatCapabilitySuffix(items[n]);
                            // const bool is_selected = (str.compare(comboPreviewValue) == 0);
                            if (ImGui::Selectable(str.c_str(), is_selected))
                                batchCtx->curInIdx = n;
                            // Set the initial focus when opening the combo (scrolling + keyboard navigation focus)
                            if (is_selected)
                            {
                                ImGui::SetItemDefaultFocus();
                            }
                        }
                        if (batchCtx->lastInIdx != batchCtx->curInIdx)
                        {
                            batchCtx->batchInputFormat = items[batchCtx->curInIdx];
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
        if (ImGuiFileDialog::Instance()->Display("BatchInputDirDlgKey"))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
                batchCtx->batchInputDir = ImGuiFileDialog::Instance()->GetCurrentPath();
            ImGuiFileDialog::Instance()->Close();
        }
        batchCtx->batchOutputWidth = batchCtx->batchInputWidth;
        batchCtx->batchOutputHeight = batchCtx->batchInputHeight;
        //////////////////////////////////////////////////////////////
        // ---- Output section ----
        ImGui::SeparatorText(_T("Dst Settings"));
        ImGui::TextUnformatted(_T("Output Directory"));
        ImGui::SameLine();
        char outputDirBuf[512] = {};
        strncpy(outputDirBuf, batchCtx->batchOutputDir.c_str(), sizeof(outputDirBuf) - 1);
        ImGui::PushItemWidth(400);
        if (ImGui::InputText("##outputDir", outputDirBuf, sizeof(outputDirBuf),
            ImGuiInputTextFlags_EnterReturnsTrue))
            batchCtx->batchOutputDir = outputDirBuf;
        ImGui::PopItemWidth();
        ImGui::SameLine();
        if (ImGui::Button(_T("Browse##output")))
        {
            IGFD::FileDialogConfig config;
            config.path = batchCtx->batchOutputDir.empty() ? "." : batchCtx->batchOutputDir;
            ImGuiFileDialog::Instance()->OpenDialog("BatchOutputDirDlgKey",
                _T("Choose Directory"), nullptr, config);
        }
        if (ImGuiFileDialog::Instance()->Display("BatchOutputDirDlgKey"))
        {
            if (ImGuiFileDialog::Instance()->IsOk())
                batchCtx->batchOutputDir = ImGuiFileDialog::Instance()->GetCurrentPath();
            ImGuiFileDialog::Instance()->Close();
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(_T("Output Format"));
        ImGui::SameLine();
        std::string previewOutFmt = Format::MapFormatToString(fmtItems[batchCtx->lastOutIdx])
            + FormatCapabilitySuffix(fmtItems[batchCtx->lastOutIdx]);
        ImGui::PushItemWidth(200);
        ImGuiComboFlags comboFlags = 0;
        if (ImGui::BeginCombo("##outFormat", previewOutFmt.c_str(), comboFlags))
        {
            for (int n = 0; n < (int)fmtItems.size(); n++)
            {
                bool sel = (batchCtx->curOutIdx == n);
                std::string s = Format::MapFormatToString(fmtItems[n])
                    + FormatCapabilitySuffix(fmtItems[n]);
                if (ImGui::Selectable(s.c_str(), sel))
                    batchCtx->curOutIdx = n;
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        if (batchCtx->lastOutIdx != batchCtx->curOutIdx)
        {
            batchCtx->batchOutputFormat = fmtItems[batchCtx->curOutIdx];
        }
        batchCtx->lastOutIdx = batchCtx->curOutIdx;
        ImGui::PopItemWidth();
        // ---- Scan files ----
        ImGui::SeparatorText(_T("Dir Operation"));
        if (ImGui::Button(_T("Scan Files"), ImVec2(200, 0)))
        {
            if (!batchCtx->batchInputDir.empty())
            {
                std::vector<std::string> extensions = Format::GetExtensionsFromFormat(batchCtx->batchInputFormat);
                auto files = ScanDirectoryByExtensions(batchCtx->batchInputDir, extensions);
                batchCtx->batchInFileList = files;
                if (!batchCtx->batchOutputDir.empty())
                {
                    for (auto item : files)
                    {
                        std::string fileName = ImageUtils::GetFileName(item);
                        auto extension = Format::MapFormatToString(batchCtx->batchOutputFormat);
#ifdef _WIN32
                        std::string dstfile = batchCtx->batchOutputDir + "\\" + fileName + "." + extension;
#else
                        std::string dstfile = batchCtx->batchOutputDir + "/" + fileName + "." + extension;
#endif
                        // Skip if already in the output list
                        if (std::find(batchCtx->batchOutFileList.begin(),
                            batchCtx->batchOutFileList.end(), dstfile)
                            != batchCtx->batchOutFileList.end())
                            continue;
                        batchCtx->batchOutFileList.push_back(dstfile);
                        BatchContext::BatchProStatus status;
                        status.inFile = item;
                        status.outFile = dstfile;
                        batchCtx->batchProStatus.push_back(status);
                    }
                }
            }
        }
        if (running)
            ImGui::BeginDisabled();
        ImGui::SameLine();
        if (ImGui::Button(_T("Start Convert"), ImVec2(200, 0)))
        {
            if (!batchCtx->batchProStatus.empty())
            {
                batchCtx->batchRunning = true;
                batchCtx->batchThread = std::thread(BatchConvertThreadProc, batchCtx);
            }
        }
        if (running)
            ImGui::EndDisabled();
        // ---- Conversion controls ----
        if (running)
        {
            ImGui::SameLine();
            if (ImGui::Button(_T("Cancel"), ImVec2(200, 0)))
            {
                batchCtx->batchRunning = false;
                // Join previous batch thread if it finished (safety for re-click)
                if (batchCtx->batchThread.joinable())
                    batchCtx->batchThread.join();
            }
        }
        ImGui::SeparatorText(_T("Transfer Result"));
        // When using ScrollX or ScrollY we need to specify a size for our table container!
        // Otherwise by default the table will fit all available space, like a BeginChild() call.
        if (!batchCtx->batchProStatus.empty())
        {
            float textBaseHeight = ImGui::GetTextLineHeight();
            ImVec2 outerSize = ImVec2(0.0f, textBaseHeight * 8);
            static ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersV | ImGuiTableFlags_Resizable |
                ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable;
            int fileCnt = batchCtx->batchProStatus.size();
            if (ImGui::BeginTable("processTable", 3, flags, outerSize))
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
                        ImGui::TableNextRow();
                        for (int column = 0; column < 3; column++)
                        {
                            ImGui::TableSetColumnIndex(column);
                            switch (column)
                            {
                            case 0:
                                ImGui::Text("%s", batchCtx->batchProStatus[row].inFile.c_str());
                                break;
                            case 1:
                                ImGui::Text("%s", batchCtx->batchProStatus[row].outFile.c_str());
                                break;
                            case 2:
                                ImGui::Text("%d", batchCtx->batchProStatus[row].proStatus);
                                break;
                            default:break;
                            }
                        }
                    }
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

} // namespace Application
