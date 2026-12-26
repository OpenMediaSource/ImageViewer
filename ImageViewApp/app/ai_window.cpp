// Operation > AI panel.
//
// The panel never calls the plugin itself: the model list comes from the
// AiModelCatalog worker and the inference runs in AiJob, so opening the window or
// dragging a slider cannot freeze the UI thread on a sandbox round trip.

#include "app_common.h"
#include "app_config.h"
#include "app_fs.h"
#include "app_ui_common.h"
#include "fmt_trans_utils.h"
#include "ai_window.h"
#include "viewer_session.h"

namespace Application
{
    static AppContext& appContext = GetAppContext();

    namespace
    {
        const char* OpLabel(int opcode)
        {
            return opcode == IVP_OP_AI_DENOISE ? _T("AI Denoise")
                                               : _T("AI Super Resolution");
        }

        // Models that serve `opcode`, in manifest order. Unusable ones stay in
        // the list when the caller asked for them so the reason is visible.
        std::vector<Plugins::AiModelInfo> ModelsForOp(
            const std::vector<Plugins::AiModelInfo>& models, int opcode)
        {
            const uint32_t bit = IVP_CAP_BIT(opcode);
            std::vector<Plugins::AiModelInfo> result;
            for (const Plugins::AiModelInfo& model : models)
            {
                if ((model.opMask & bit) != 0)
                    result.push_back(model);
            }
            return result;
        }

        const Plugins::AiModelInfo* FindModel(
            const std::vector<Plugins::AiModelInfo>& models,
            const std::string& id)
        {
            for (const Plugins::AiModelInfo& model : models)
            {
                if (model.id == id)
                    return &model;
            }
            return nullptr;
        }
    } // namespace

    void RenderAiWindow(ImageContext* imgCtx)
    {
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2 windowPos = ImVec2(frameSize.x * 0.60f, frameSize.y * 0.10f);
        ImVec2 windowSize = ImVec2(560.0f, 620.0f);
        if (windowPos.x + windowSize.x > frameSize.x)
            windowPos.x = IM_MAX(20.0f, frameSize.x - windowSize.x - 20.0f);
        if (windowPos.y + windowSize.y > frameSize.y)
            windowPos.y = IM_MAX(20.0f, frameSize.y - windowSize.y - 20.0f);
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(480.0f, 460.0f),
            ImVec2(FLT_MAX, FLT_MAX));

        char winBuf[160];
        snprintf(winBuf, sizeof(winBuf), "%s - ImageID %d##ai%d",
            _T("AI Window"), imgCtx->imageID, imgCtx->imageID);
        if (!ImGui::Begin(winBuf, &imgCtx->aiOpen))
        {
            ImGui::End();
            return;
        }
        IMGUI_APP_MARKER("Image/AI");

        const ImVec4 okColor(0.35f, 0.85f, 0.45f, 1.0f);
        const ImVec4 errColor(0.95f, 0.35f, 0.35f, 1.0f);
        const ImVec4 warnColor(1.0f, 0.75f, 0.20f, 1.0f);
        const ImVec4 mutedColor = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);

        Plugins::ImagePluginClient& client = Plugins::GetImagePluginClient();
        const bool pluginReady = client.Available()
            && client.HasOp(static_cast<uint32_t>(imgCtx->aiOp));

        // The manifest is a sandbox round trip, so it is fetched once per window
        // and on demand, never per frame.
        if (!imgCtx->aiModelsRequested && pluginReady)
        {
            imgCtx->aiModels.Refresh(true);
            imgCtx->aiModelsRequested = true;
        }

        // ---- Source ----
        ImGui::SeparatorText(_T("Source"));
        if (ImGui::BeginTable("##aiSrc", 2, ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 96.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("File"));
            ImGui::TableSetColumnIndex(1);
            ImGui::TextWrapped("%s",
                ImageUtils::GetFileName(imgCtx->path).c_str());

            char sizeBuf[64];
            snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d", imgCtx->width,
                imgCtx->height);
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

        const bool running = imgCtx->ai.IsRunning();
        const bool hasSource = !imgCtx->image.Empty();
        int effectiveFormat = imgCtx->aiFormat != 0
            ? imgCtx->aiFormat : imgCtx->format;
        std::string outPath = BuildAiOutputPath(imgCtx->path, imgCtx->aiOutDir,
            effectiveFormat);

        // ---- Settings ----
        ImGui::SeparatorText(_T("AI Settings"));
        ImGui::BeginDisabled(running);
        if (ImGui::BeginTable("##aiSettings", 2, ImGuiTableFlags_SizingFixedFit))
        {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 96.0f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            // Operation
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Operation"));
            ImGui::TableSetColumnIndex(1);
            {
                static const char* const kOpNames[] = {
                    "Super Resolution", "Denoise"
                };
                static const int kOpCodes[] = {
                    IVP_OP_AI_SUPERRES, IVP_OP_AI_DENOISE
                };
                int opIndex = imgCtx->aiOp == IVP_OP_AI_DENOISE ? 1 : 0;
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::Combo("##aiOp", &opIndex, kOpNames,
                        IM_COUNTOF(kOpNames)))
                {
                    imgCtx->aiOp = kOpCodes[opIndex];
                    // The previous pick may not serve the new op.
                    imgCtx->aiModelId.clear();
                    imgCtx->aiModelsRequested = false;
                }
            }

            // Model
            std::vector<Plugins::AiModelInfo> catalogSnapshot;
            std::string catalogError;
            catalogSnapshot = imgCtx->aiModels.Snapshot(catalogError);
            const std::vector<Plugins::AiModelInfo> models =
                ModelsForOp(catalogSnapshot, imgCtx->aiOp);
            const Plugins::AiModelInfo* selectedModel =
                FindModel(models, imgCtx->aiModelId);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Model"));
            ImGui::TableSetColumnIndex(1);
            {
                std::string preview = _T("Plugin default");
                if (!imgCtx->aiModelId.empty())
                {
                    preview = selectedModel != nullptr
                        ? selectedModel->name.empty()
                            ? imgCtx->aiModelId : selectedModel->name
                        : imgCtx->aiModelId;
                }
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::BeginCombo("##aiModel", preview.c_str()))
                {
                    if (ImGui::Selectable(_T("Plugin default"),
                            imgCtx->aiModelId.empty()))
                    {
                        imgCtx->aiModelId.clear();
                    }
                    for (const Plugins::AiModelInfo& model : models)
                    {
                        std::string label = model.name.empty()
                            ? model.id : model.name + " (" + model.id + ")";
                        if (!model.usable)
                            label += " - " + std::string(_T("unavailable"));
                        const bool selected = model.id == imgCtx->aiModelId;
                        if (ImGui::Selectable(label.c_str(), selected,
                                model.usable ? 0 : ImGuiSelectableFlags_Disabled))
                        {
                            imgCtx->aiModelId = model.id;
                        }
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
                if (imgCtx->aiModels.Busy())
                {
                    ImGui::TextColored(mutedColor, "%s",
                        _T("Reading models from the plugin..."));
                }
                else if (!catalogError.empty())
                {
                    ImGui::TextColored(errColor, "%s", catalogError.c_str());
                }
                ImGui::SameLine();
                ImGui::BeginDisabled(!pluginReady || imgCtx->aiModels.Busy());
                if (ImGui::SmallButton(_T("Refresh##aiModels")))
                    imgCtx->aiModels.Refresh(true);
                ImGui::EndDisabled();
                if (selectedModel != nullptr)
                {
                    if (!selectedModel->license.empty())
                    {
                        ImGui::TextColored(mutedColor, "%s %s",
                            _T("License:"), selectedModel->license.c_str());
                    }
                    if (!selectedModel->usable && !selectedModel->reason.empty())
                    {
                        ImGui::TextColored(warnColor, "%s",
                            selectedModel->reason.c_str());
                    }
                }
            }

            // Scale (super-resolution only, and only when the model allows one)
            if (imgCtx->aiOp == IVP_OP_AI_SUPERRES)
            {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Scale"));
                ImGui::TableSetColumnIndex(1);
                const int modelScale = selectedModel != nullptr
                    ? selectedModel->scale : 0;
                if (modelScale > 0)
                {
                    char scaleBuf[32];
                    snprintf(scaleBuf, sizeof(scaleBuf), "%dx", modelScale);
                    ImGui::TextUnformatted(scaleBuf);
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("%s", _T("The factor comes from the model"));
                    imgCtx->aiScale = modelScale;
                }
                else
                {
                    ImGui::SetNextItemWidth(-1.0f);
                    ImGui::InputInt("##aiScale", &imgCtx->aiScale, 1, 1);
                    imgCtx->aiScale = IM_CLAMP(imgCtx->aiScale, 0, 8);
                    ImGui::TextColored(mutedColor, "%s",
                        _T("0 uses the model's own factor"));
                }
            }

            // The model knows the tile edge and halo it was trained for, so 0 and
            // -1 mean "use the manifest" and the line underneath shows what that
            // actually resolves to before the run starts.
            const int modelTile = selectedModel != nullptr && selectedModel->tileSize > 0
                ? static_cast<int>(selectedModel->tileSize) : kDefaultAiTileSize;
            const int effectiveTile = imgCtx->aiTileSize > 0
                ? imgCtx->aiTileSize : modelTile;
            const int modelHalo = selectedModel != nullptr
                ? static_cast<int>(selectedModel->overlap) : 0;
            const int effectiveHalo = imgCtx->aiOverlap >= 0
                ? imgCtx->aiOverlap : modelHalo;

            // Grid
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Tile Size"));
            ImGui::TableSetColumnIndex(1);
            {
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputInt("##aiTile", &imgCtx->aiTileSize, 32, 128);
                imgCtx->aiTileSize = imgCtx->aiTileSize <= 0
                    ? 0 : IM_CLAMP(imgCtx->aiTileSize, 64, 2048);
                const int tiles = AiTileCount(imgCtx->width, imgCtx->height,
                    effectiveTile);
                if (imgCtx->aiTileSize > 0)
                {
                    ImGui::TextColored(mutedColor, _T("%d tile(s)"), tiles);
                }
                else
                {
                    ImGui::TextColored(mutedColor, _T("Model default (%d px), %d tile(s)"),
                        effectiveTile, tiles);
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Overlap"));
            ImGui::TableSetColumnIndex(1);
            {
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputInt("##aiOverlap", &imgCtx->aiOverlap, 4, 16);
                if (imgCtx->aiOverlap == 0)
                {
                    imgCtx->aiOverlap = 0;
                }
                else if (imgCtx->aiOverlap < 0)
                {
                    imgCtx->aiOverlap = -1;
                }
                else
                {
                    imgCtx->aiOverlap = IM_CLAMP(imgCtx->aiOverlap, 1,
                        effectiveTile / 2);
                }
                if (imgCtx->aiOverlap < 0)
                {
                    ImGui::TextColored(mutedColor, _T("Model default (%d px per side)"),
                        effectiveHalo);
                }
                else
                {
                    ImGui::TextColored(mutedColor, "%s",
                        _T("Real neighbour pixels per side, cropped after inference"));
                }
            }

            // Backend / precision
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Backend"));
            ImGui::TableSetColumnIndex(1);
            {
                static const char* const kBackendNames[] = { "Auto", "CPU" };
                static const int kBackendCodes[] = {
                    IVP_AI_BACKEND_AUTO, IVP_AI_BACKEND_CPU
                };
                int backendIndex = imgCtx->aiBackend == IVP_AI_BACKEND_CPU
                    ? 1 : 0;
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::Combo("##aiBackend", &backendIndex, kBackendNames,
                        IM_COUNTOF(kBackendNames)))
                {
                    imgCtx->aiBackend = kBackendCodes[backendIndex];
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Precision"));
            ImGui::TableSetColumnIndex(1);
            {
                // FP16 is a GPU-provider feature; the CPU backend would reject it
                // at run time, so it is offered but disabled until such a backend
                // is actually compiled in.
                static const char* const kPrecisionNames[] = {
                    "Auto", "FP32", "FP16 (GPU only)"
                };
                static const int kPrecisionCodes[] = {
                    IVP_AI_PRECISION_AUTO, IVP_AI_PRECISION_FP32,
                    IVP_AI_PRECISION_FP16
                };
                int precisionIndex = 0;
                for (int i = 0; i < IM_COUNTOF(kPrecisionCodes); ++i)
                {
                    if (kPrecisionCodes[i] == imgCtx->aiPrecision)
                        precisionIndex = i;
                }
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::BeginCombo("##aiPrecision", kPrecisionNames[precisionIndex]))
                {
                    for (int i = 0; i < IM_COUNTOF(kPrecisionCodes); ++i)
                    {
                        const bool selectable =
                            kPrecisionCodes[i] != IVP_AI_PRECISION_FP16;
                        if (ImGui::Selectable(kPrecisionNames[i],
                                i == precisionIndex,
                                selectable ? 0 : ImGuiSelectableFlags_Disabled))
                        {
                            imgCtx->aiPrecision = kPrecisionCodes[i];
                        }
                    }
                    ImGui::EndCombo();
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Max VRAM"));
            ImGui::TableSetColumnIndex(1);
            {
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputInt("##aiVram", &imgCtx->aiMaxVramMb, 256, 1024);
                imgCtx->aiMaxVramMb = IM_CLAMP(imgCtx->aiMaxVramMb, 0, 65536);
                ImGui::TextColored(mutedColor, "%s",
                    imgCtx->aiMaxVramMb > 0
                        ? _T("Models that do not fit in this budget are refused")
                        : _T("0 = let the plugin budget its own model cache"));
            }

            // Output
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Format Scope"));
            ImGui::TableSetColumnIndex(1);
            RenderFormatScopeCombo("##aiScope", &imgCtx->aiScope,
                appContext.writableFormats, imgCtx->aiFormat, -1.0f);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output Format"));
            ImGui::TableSetColumnIndex(1);
            {
                const std::vector<int>& writable = appContext.writableFormats;
                const std::vector<int> scopeItems = BuildScopeFormatList(writable,
                    imgCtx->aiScope, imgCtx->aiFormat);
                if (imgCtx->aiFormat != 0 &&
                    Format::GetFormatIndexIn(scopeItems, imgCtx->aiFormat) < 0)
                {
                    imgCtx->aiFormat = 0;
                }
                int formatIdx = 0;
                if (imgCtx->aiFormat != 0)
                {
                    const int found = Format::GetFormatIndexIn(scopeItems,
                        imgCtx->aiFormat);
                    formatIdx = found >= 0 ? found + 1 : 0;
                }
                std::string preview = _T("Same as source");
                if (formatIdx > 0)
                {
                    const int format = scopeItems[static_cast<size_t>(formatIdx - 1)];
                    preview = Format::MapFormatToString(format)
                        + FormatCapabilitySuffix(format);
                }
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::BeginCombo("##aiFormat", preview.c_str()))
                {
                    if (ImGui::Selectable(_T("Same as source"), formatIdx == 0))
                        imgCtx->aiFormat = 0;
                    for (int item = 0; item < static_cast<int>(scopeItems.size());
                        ++item)
                    {
                        const int format = scopeItems[static_cast<size_t>(item)];
                        const std::string label =
                            Format::MapFormatToString(format)
                            + FormatCapabilitySuffix(format);
                        if (ImGui::Selectable(label.c_str(), formatIdx == item + 1))
                            imgCtx->aiFormat = format;
                        if (formatIdx == item + 1)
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
                if (imgCtx->aiOutDir.empty())
                    imgCtx->aiOutDir = GetDirectoryFromFilePath(imgCtx->path);
                const float browseWidth = 96.0f;
                char dirBuf[512];
                snprintf(dirBuf, sizeof(dirBuf), "%s", imgCtx->aiOutDir.c_str());
                ImGui::SetNextItemWidth(
                    -(browseWidth + ImGui::GetStyle().ItemSpacing.x));
                ImGui::InputText("##aiOutDir", dirBuf, sizeof(dirBuf),
                    ImGuiInputTextFlags_ElideLeft);
                if (ImGui::IsItemDeactivatedAfterEdit())
                    imgCtx->aiOutDir = FmtTransTrim(dirBuf);
                ImGui::SameLine();
                if (ImGui::Button(_T("Browse##aiOutDir"),
                        ImVec2(browseWidth, 0.0f)))
                {
                    char dlgKey[64];
                    snprintf(dlgKey, sizeof(dlgKey), "AiDirDlg_%d",
                        imgCtx->imageID);
                    IGFD::FileDialogConfig config;
                    config.path = imgCtx->aiOutDir.empty() ? "." : imgCtx->aiOutDir;
                    ImGuiFileDialog::Instance()->OpenDialog(dlgKey,
                        _T("Choose Directory"), nullptr, config);
                }
            }

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(_T("Output"));
            ImGui::TableSetColumnIndex(1);
            effectiveFormat = imgCtx->aiFormat != 0
                ? imgCtx->aiFormat : imgCtx->format;
            outPath = BuildAiOutputPath(imgCtx->path, imgCtx->aiOutDir,
                effectiveFormat);
            ImGui::PushStyleColor(ImGuiCol_Text, mutedColor);
            ImGui::TextWrapped("%s", outPath.c_str());
            ImGui::PopStyleColor();

            ImGui::EndTable();
        }
        ImGui::EndDisabled();

        char dlgKey[64];
        snprintf(dlgKey, sizeof(dlgKey), "AiDirDlg_%d", imgCtx->imageID);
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
                std::string dir = ImGuiFileDialog::Instance()->GetCurrentPath();
                if (!dir.empty())
                    imgCtx->aiOutDir = dir;
            }
            ImGuiFileDialog::Instance()->Close();
        }

        ImGui::Spacing();

        if (!pluginReady)
        {
            ImGui::TextColored(errColor, "%s",
                client.LastError().empty()
                    ? _T("AI plugin unavailable") : client.LastError().c_str());
            ImGui::TextWrapped("%s", _T("Install imageai_plugin in plugins/imageai and list it in plugins/plugins.conf"));
        }

        // ---- Actions / progress ----
        const bool canStart = hasSource && !running && !imgCtx->isLoading &&
            pluginReady;
        if (running)
        {
            AiResult progress = imgCtx->ai.SnapshotResult();
            ImGui::ProgressBar(progress.progress / 100.0f,
                ImVec2(ImGui::GetContentRegionAvail().x, 0.0f));
            ImGui::TextColored(warnColor, "%s",
                progress.phaseKey.empty()
                    ? _T("Running AI...") : _T(progress.phaseKey.c_str()));
            const AiTiming timing = imgCtx->ai.SnapshotTiming();
            if (timing.tilesDone > 0)
            {
                ImGui::TextColored(mutedColor,
                    _T("%d/%d tile(s), %.0f ms each, %.1f s total"),
                    timing.tilesDone, timing.tilesTotal, timing.averageTileMs,
                    timing.elapsedMs / 1000.0);
            }
            if (ImGui::Button(_T("Cancel")))
            {
                imgCtx->ai.Cancel();
                // The job stops between tiles; this aborts the tile already in
                // flight, so one slow model call cannot hold up the cancel.
                client.CancelCurrent();
            }
        }
        else
        {
            ImGui::BeginDisabled(!canStart);
            if (ImGui::Button(_T("Run AI"), ImVec2(200.0f, 0.0f)))
            {
                AiSettings settings;
                settings.inputPath = imgCtx->path;
                settings.outputDir = imgCtx->aiOutDir;
                settings.outputFormat = effectiveFormat;
                settings.opcode = imgCtx->aiOp;
                settings.modelId = imgCtx->aiModelId;
                settings.scale = imgCtx->aiScale;
                settings.tileSize = imgCtx->aiTileSize;
                settings.overlap = imgCtx->aiOverlap;
                settings.backend = imgCtx->aiBackend;
                settings.precision = imgCtx->aiPrecision;

                // Same source preference as the other per-image operations: keep
                // the pixels already in the requested format, otherwise take the
                // decoded original for native formats.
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
                    imgCtx->aiResult = AiResult();
                    imgCtx->ai.Start(settings, src, src.Format());
                    LOGI("AI started: %s op %d -> %s\n", imgCtx->path.c_str(),
                        settings.opcode, outPath.c_str());
                }
            }
            ImGui::EndDisabled();
            if (!canStart && ImGui::IsItemHovered(
                    ImGuiHoveredFlags_AllowWhenDisabled))
            {
                if (!hasSource)
                    ImGui::SetTooltip("%s", _T("Source image is not available"));
                else if (imgCtx->isLoading)
                    ImGui::SetTooltip("%s", _T("Image is still loading"));
                else if (!pluginReady)
                    ImGui::SetTooltip("%s", _T("AI plugin unavailable"));
            }
        }

        ImGui::Spacing();

        // ---- Result ----
        ImGui::SeparatorText(_T("AI Result"));
        const AiResult& result = imgCtx->aiResult;
        if (running)
        {
            ImGui::TextColored(warnColor, "%s", _T("Running AI..."));
        }
        else if (result.status == JOB_STATUS_IDLE)
        {
            ImGui::TextColored(mutedColor, "%s", _T("No AI run yet"));
        }
        else if (result.status == JOB_STATUS_SUCCESS)
        {
            ImGui::TextColored(okColor, "%s", _T("Success"));
            if (ImGui::BeginTable("##aiResult", 2, ImGuiTableFlags_SizingFixedFit))
            {
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 96.0f);
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Output"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextWrapped("%s", result.outputPath.c_str());

                char sizeBuf[64];
                snprintf(sizeBuf, sizeof(sizeBuf), "%d x %d", result.dstWidth,
                    result.dstHeight);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Size"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(sizeBuf);

                const AiTiming done = imgCtx->ai.SnapshotTiming();
                char timeBuf[96];
                snprintf(timeBuf, sizeof(timeBuf), "%d, %.0f ms each, %.1f s",
                    done.tilesDone, done.averageTileMs, done.elapsedMs / 1000.0);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(_T("Tiles"));
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(timeBuf);

                ImGui::EndTable();
            }

            if (ImGui::Button(_T("Copy Path")))
                ImGui::SetClipboardText(result.outputPath.c_str());
            ImGui::SameLine();
            const bool openable = Format::IsNormalFormat(result.dstFormat) &&
                FileExists(result.outputPath);
            ImGui::BeginDisabled(!openable);
            if (ImGui::Button(_T("Open Result")))
                OpenImageFile(&appContext, result.outputPath);
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button(_T("Open Folder")))
                FmtTransOpenFolder(GetDirectoryFromFilePath(result.outputPath));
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
