#include "app_common.h"
#include "app_ui_common.h"
#include "image_frame_nav.h"
#include "image_info_window.h"
#include "image_settings.h"
#include "image_window.h"
#include "denoise_window.h"
#include "deblur_window.h"
#include "ai_window.h"
#include "fmt_trans_window.h"
#include "rotate_window.h"
#include "scale_window.h"

namespace Application
{
    void RenderImageWindow(ImageContext* imgCtx)
    {
        // Finalize a completed AI job even when its panel is closed.
        AiResult aiDone;
        if (imgCtx->ai.Poll(aiDone))
        {
            imgCtx->aiResult = aiDone;
            char msg[600];
            if (aiDone.status == JOB_STATUS_SUCCESS)
            {
                snprintf(msg, sizeof(msg), _T("AI result written to: %s"),
                    aiDone.outputPath.c_str());
                AppNoticeMessage(_T("Success"), msg,
                    ImGuiToastType_Success, 3000);
            }
            else if (aiDone.status == JOB_STATUS_CANCELLED)
            {
                AppNoticeMessage(_T("Cancelled"), _T("AI run cancelled"),
                    ImGuiToastType_Info, 2000);
            }
            else if (aiDone.status == JOB_STATUS_FAILED)
            {
                snprintf(msg, sizeof(msg), _T("AI run failed: %s"),
                    aiDone.errorMessage.empty()
                        ? _T("Unknown error")
                        : aiDone.errorMessage.c_str());
                AppNoticeMessage(_T("Failed"), msg,
                    ImGuiToastType_Error, 5000);
            }
        }

        // Finalize a completed denoise job even when its panel is closed.
        DenoiseResult denoiseDone;
        if (imgCtx->denoise.Poll(denoiseDone))
        {
            imgCtx->denoiseResult = denoiseDone;
            char msg[600];
            if (denoiseDone.status == JOB_STATUS_SUCCESS)
            {
                snprintf(msg, sizeof(msg), _T("Denoised to: %s"),
                    denoiseDone.outputPath.c_str());
                AppNoticeMessage(_T("Success"), msg,
                    ImGuiToastType_Success, 3000);
            }
            else if (denoiseDone.status == JOB_STATUS_CANCELLED)
            {
                AppNoticeMessage(_T("Cancelled"),
                    _T("Denoise cancelled"),
                    ImGuiToastType_Info, 2000);
            }
            else if (denoiseDone.status == JOB_STATUS_FAILED)
            {
                snprintf(msg, sizeof(msg), _T("Denoise failed: %s"),
                    denoiseDone.errorMessage.empty()
                        ? _T("Unknown error")
                        : denoiseDone.errorMessage.c_str());
                AppNoticeMessage(_T("Failed"), msg,
                    ImGuiToastType_Error, 5000);
            }
        }

        // Finalize a completed scale job even when its panel is closed.
        ScaleResult scaleDone;
        if (imgCtx->scale.Poll(scaleDone))
        {
            imgCtx->scaleResult = scaleDone;
            char msg[600];
            if (scaleDone.status == JOB_STATUS_SUCCESS)
            {
                snprintf(msg, sizeof(msg), _T("Scaled to: %s"),
                    scaleDone.outputPath.c_str());
                AppNoticeMessage(_T("Success"), msg,
                    ImGuiToastType_Success, 3000);
            }
            else if (scaleDone.status == JOB_STATUS_CANCELLED)
            {
                AppNoticeMessage(_T("Cancelled"),
                    _T("Scale cancelled"),
                    ImGuiToastType_Info, 2000);
            }
            else if (scaleDone.status == JOB_STATUS_FAILED)
            {
                snprintf(msg, sizeof(msg), _T("Scale failed: %s"),
                    scaleDone.errorMessage.empty()
                        ? _T("Unknown error")
                        : scaleDone.errorMessage.c_str());
                AppNoticeMessage(_T("Failed"), msg,
                    ImGuiToastType_Error, 5000);
            }
        }

        // Finalize a completed "Image Trans" job even when its window is
        // closed, so the user still gets a notification.
        if (PollFmtTrans(imgCtx))
        {
            const FmtTransResult& result = imgCtx->fmtTransResult;
            char msg[600];
            if (result.success)
            {
                snprintf(msg, sizeof(msg), _T("Converted to: %s"),
                    result.outPath.c_str());
                AppNoticeMessage(_T("Success"), msg,
                    ImGuiToastType_Success, 3000);
                LOGI("Image Trans (%dx%d) -> %s\n",
                    result.outWidth, result.outHeight,
                    result.outPath.c_str());
            }
            else if (result.cancelled)
            {
                AppNoticeMessage(_T("Cancelled"),
                    _T("Conversion cancelled"),
                    ImGuiToastType_Info, 2000);
                LOGI("Image Trans cancelled: %s\n",
                    result.outPath.c_str());
            }
            else
            {
                snprintf(msg, sizeof(msg), _T("Convert failed: %s"),
                    result.error.empty()
                        ? _T("Unknown error") : result.error.c_str());
                AppNoticeMessage(_T("Failed"), msg,
                    ImGuiToastType_Error, 5000);
                LOGI("Image Trans failed: %s\n", result.error.c_str());
            }
        }

        GLuint textureId = 0;

        if (LoadImageData(imgCtx))
        {
            // Image already loaded (synchronous path for first frame after async completes)
            textureId = imgCtx->textureId;
        }
        else if (imgCtx->isLoading)
        {
            // Async load in progress — show default while waiting
            imgCtx->demoTextureId = GLTexture::UploadDefault(
                imgCtx->demoTextureId, &imgCtx->dataPtr);
            textureId = imgCtx->demoTextureId;
        }
        else
        {
            // Load failed or no path — show default
            imgCtx->demoTextureId = GLTexture::UploadDefault(
                imgCtx->demoTextureId, &imgCtx->dataPtr);
            textureId = imgCtx->demoTextureId;
        }

        unsigned char* dataPtr = imgCtx->dataPtr;
        const size_t width = imgCtx->width, height = imgCtx->height, channels = imgCtx->channels;
        // Our state
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        ImGuiImage::State& zoomState = imgCtx->zoomState;
        zoomState.textureSize = ImVec2(width, height);

        ImVec2 displaySize{ 0, 0 };
        ImVec2 frameSize = ImGui::GetMainViewport()->Size;
        ImVec2& imageWindowPos = imgCtx->initialPos;
        ImVec2& imageWindowSize = imgCtx->initialSize;
        // ---- Window flags (maximized = no decorations) ----
        ImGuiWindowFlags windowFlags = ImGuiWindowFlags_MenuBar;
        if (imgCtx->isMaximized)
            windowFlags |= ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoMove;

        // ---- Window position / size (maximized = fill viewport) ----
        if (imgCtx->isMaximized)
        {
            ImGuiViewport* vp = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(vp->Pos);
            ImGui::SetNextWindowSize(vp->Size);
        }
        else if (imgCtx->needsRestore)
        {
            // Force-restore saved position/size after un-maximize.
            // ImGuiCond_Always is required because ImGuiCond_Once would
            // be ignored (the window already has a stored position from
            // the maximized state).
            ImGui::SetNextWindowPos(imgCtx->savedPos, ImGuiCond_Always);
            ImGui::SetNextWindowSize(imgCtx->savedSize, ImGuiCond_Always);
            imgCtx->needsRestore = false;
        }
        else
        {
            ImGui::SetNextWindowPos(imageWindowPos, ImGuiCond_Once);
            ImGui::SetNextWindowSize(imageWindowSize, ImGuiCond_Once);
        }

        char winTitle[256] = {};
        {
            char display[256];
            char frameSuffix[48] = "";
            if (imgCtx->frameCount > 1)
            {
                snprintf(frameSuffix, sizeof(frameSuffix), " [%d/%d]",
                    imgCtx->currentFrame + 1, imgCtx->frameCount);
            }
            sprintf(display, _T("Image ID %d :%s%s%s"),
                imgCtx->imageID,
                imgCtx->path.c_str(),
                frameSuffix,
                imgCtx->isLoading ? _T(" [Loading...]") : "");
            snprintf(winTitle, sizeof(winTitle), "%s##imgViewer%d", display, imgCtx->imageID);
        }
        if (ImGui::Begin(winTitle, &imgCtx->imgWindowOpen, windowFlags))
        {
            IMGUI_APP_MARKER("Image");

            if (ShouldRenderManualSettingsPrompt(imgCtx))
            {
                RenderManualSettingsPrompt();
            }

            // Capture the real window geometry before any menu popup is
            // opened. Inside a popup GetWindowPos/GetWindowSize would return
            // the popup's geometry, which is tiny and would corrupt the
            // saved size used to restore the window after maximizing.
            const ImVec2 windowPos = ImGui::GetWindowPos();
            const ImVec2 windowSize = ImGui::GetWindowSize();

            // ---- F11 / Ctrl+F: toggle maximize / restore ----
            bool toggleMax = false;
            if (ImGui::IsKeyPressed(ImGuiKey_F11))
                toggleMax = true;
            if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F))
                toggleMax = true;

            if (toggleMax)
            {
                if (imgCtx->isMaximized)
                {
                    imgCtx->isMaximized = false;
                    imgCtx->needsRestore = true;
                }
                else
                {
                    imgCtx->savedPos = windowPos;
                    imgCtx->savedSize = windowSize;
                    imgCtx->isMaximized = true;
                }
            }
            //ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8, 16));
            // ---- Menu bar (hidden when maximized) ----
            if (ImGui::BeginMenuBar())
            {
                if (ImGui::BeginMenu(_T("View")))
                {
                    IMGUI_APP_MARKER("Menu/View");
                    ImGui::MenuItem(_T("CtrlPanel"), "", &imgCtx->ctrlWindowOpen);
                    ImGui::MenuItem(_T("HexPanel"), "", &imgCtx->hexWindowOpen);
                    ImGui::MenuItem(_T("InfoPanel"), "", &imgCtx->infoWindowOpen);
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(_T("Window")))
                {
                    IMGUI_APP_MARKER("Menu/Window");
                    if (ImGui::MenuItem(_T("MaxView"), _T("F11"), &imgCtx->isMaximized))
                    {
                        if (imgCtx->isMaximized)
                        {
                            imgCtx->savedPos = windowPos;
                            imgCtx->savedSize = windowSize;
                        }
                        else
                        {
                            imgCtx->needsRestore = true;
                        }
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu(_T("Operation")))
                {
                    IMGUI_APP_MARKER("Menu/Operation");
                    ImGui::MenuItem(_T("Format Trans"), "", &imgCtx->formatTransOpen);
                    ImGui::MenuItem(_T("Denoise"), "", &imgCtx->denoiseOpen);
                    ImGui::MenuItem(_T("Deblur..."), "", &imgCtx->deblurOpen);
                    if (ImGui::BeginMenu(_T("AI")))
                    {
                        IMGUI_APP_MARKER("Menu/Operation/AI");
                        Plugins::ImagePluginClient& aiPlugin =
                            Plugins::GetImagePluginClient();
                        const bool aiReady = aiPlugin.Available();
                        const bool superResReady =
                            aiReady && aiPlugin.HasOp(IVP_OP_AI_SUPERRES);
                        const bool aiDenoiseReady =
                            aiReady && aiPlugin.HasOp(IVP_OP_AI_DENOISE);
                        // A greyed entry with no reason reads as a broken
                        // feature, so the discovery error is shown in place.
                        if (!aiReady)
                        {
                            const std::string& why = aiPlugin.LastError();
                            ImGui::TextDisabled("%s", why.empty()
                                ? _T("AI plugin unavailable") : why.c_str());
                            ImGui::TextDisabled("%s",
                                _T("Put imageai_plugin in plugins/imageai and list it in plugins/plugins.conf"));
                            ImGui::Separator();
                        }
                        if (ImGui::MenuItem(_T("Super Resolution..."), "",
                                false, superResReady))
                        {
                            imgCtx->aiOp = IVP_OP_AI_SUPERRES;
                            imgCtx->aiModelId.clear();
                            imgCtx->aiModelsRequested = false;
                            imgCtx->aiOpen = true;
                        }
                        if (ImGui::MenuItem(_T("Denoise..."), "", false,
                                aiDenoiseReady))
                        {
                            imgCtx->aiOp = IVP_OP_AI_DENOISE;
                            imgCtx->aiModelId.clear();
                            imgCtx->aiModelsRequested = false;
                            imgCtx->aiOpen = true;
                        }
                        ImGui::EndMenu();
                    }
                    ImGui::MenuItem(_T("Scale"), "", &imgCtx->scaleOpen);
                    ImGui::MenuItem(_T("Rotate..."), "", &imgCtx->rotateOpen);
                    ImGui::MenuItem(_T("Split Frames..."), "", &imgCtx->splitOpen);
                    ImGui::EndMenu();
                }
                RenderImageSettingMenu(imgCtx);
                ImGui::EndMenuBar();
            }
            //ImGui::PopStyleVar();
            // --- Loading indicator ---
            if (imgCtx->isLoading)
            {
                ImVec2 avail = ImGui::GetContentRegionAvail();
                ImGui::SetCursorPos(ImVec2(
                    avail.x * 0.5f - 100.0f,
                    avail.y * 0.3f));
                ImGui::BeginGroup();
                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                    _T("Loading image..."));
                // Spinner animation using frame counter
                static const char spinner[] = { '|', '/', '-', '\\' };
                int frameIdx = (ImGui::GetFrameCount() / 10) % 4;
                ImGui::SameLine();
                ImGui::Text("%c", spinner[frameIdx]);

                ImGui::Spacing();
                ImGui::TextWrapped(_T("File: %s"), imgCtx->path.c_str());
                ImGui::EndGroup();
            }
            else
            {
                displaySize = ImGui::GetContentRegionAvail();
                if (imgCtx->frameCount > 1)
                {
                    // The overlay is drawn inside the zoomable image's child
                    // so the controls float at the bottom center of the image.
                    ImGuiImage::Zoomable(textureId, displaySize, &zoomState,
                        &DrawFrameOverlay, imgCtx);
                }
                else
                {
                    ImGuiImage::Zoomable(textureId, displaySize, &zoomState);
                }
                if (imgCtx->frameCount > 1 &&
                    !ImGui::GetIO().WantTextInput &&
                    ImGui::IsWindowFocused(
                        ImGuiFocusedFlags_RootAndChildWindows))
                {
                    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
                        RequestFrame(imgCtx, imgCtx->currentFrame - 1);
                    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
                        RequestFrame(imgCtx, imgCtx->currentFrame + 1);
                }
                // The inspector reads the zoom/pan adjusted pixel from the
                // widget state (top-left origin, pixel units) instead of
                // re-deriving UV from the display rect, which ignored zoom.
                const ImVec2 mousePos = zoomState.mousePosition;
                // mousePosition is clamped to the texture, so hovering the
                // letterbox bars would otherwise inspect the nearest edge
                // pixel. Require the pointer to be over the drawn image itself.
                const bool mouseOnImage = zoomState.mouseInsideImage &&
                    mousePos.x >= 0.0f && mousePos.x <= (float)width &&
                    mousePos.y >= 0.0f && mousePos.y <= (float)height;
                if (io.KeyShift && io.MouseDown[0] && mouseOnImage &&
                    imgCtx->hasImageLoaded && !imgCtx->image.Empty() &&
                    dataPtr != nullptr)
                {
                    ImageInspect::inspect((int)width, (int)height, (int)channels,
                        dataPtr, mousePos);
                }
            }
        }
        ImGui::End();
        if (imgCtx->ctrlWindowOpen)
        {
            //ImVec2 frameSize = ImGui::GetMainViewport()->Size;
            // Position controls panel to the right of the image window, using
            // the same cascade offset so they stay together.
            ImVec2 controlsWindowPos = ImVec2(
                imgCtx->initialPos.x,
                imgCtx->initialPos.y + imgCtx->initialSize.y + 30);
            ImVec2 controlsWindowSize = ImVec2(frameSize.x * 0.4f, frameSize.y * 0.2f);
            ImGui::SetNextWindowPos(controlsWindowPos, ImGuiCond_Appearing);
            ImGui::SetNextWindowSize(controlsWindowSize, ImGuiCond_Appearing);
            {
                char windowTile[256] = {};
                {
                    char display[128];
                    sprintf(display, _T("ImageID %d Controls"), imgCtx->imageID);
                    snprintf(windowTile, sizeof(windowTile), "%s##imgCtrls", display);
                }
                ImGui::Begin(windowTile, &imgCtx->ctrlWindowOpen);
                ImGui::SameLine();
                ImGui::Checkbox(_T("Enable Zoom/Pan"), &zoomState.zoomPanEnabled);
                ImGui::SameLine();
                ImGui::Checkbox(_T("Maintain Aspect Ratio"), &zoomState.maintainAspectRatio);
                ImGui::SameLine();
                if (ImGui::Button(_T("Reset Zoom/Pan")))
                {
                    zoomState.zoomLevel = 1.0f;
                    zoomState.panOffset = ImVec2(0.0f, 0.0f);
                }
                ImGui::Separator();
                ImGui::Text(_T("Texture Size: %zu x %zu"), width, height);
                ImGui::SameLine();
                ImGui::Text(_T("Display Size: %.0f x %.0f"), zoomState.displaySize.x, zoomState.displaySize.y);
                ImGui::SameLine();
                ImGui::Text(_T("Zoom Level: %.2f%%"), zoomState.zoomLevel * 100.0f);
                ImGui::Separator();
                ImGui::Text(_T("Pan Offset: (%.2f, %.2f)"), zoomState.panOffset.x * width,
                    zoomState.panOffset.y * height);
                ImGui::SameLine();
                ImGui::Text(_T("Mouse Pos: (%.2f, %.2f)"), zoomState.mousePosition.x,
                    zoomState.mousePosition.y);
                ImGui::End();
            }
        }
        if (imgCtx->hexWindowOpen)
        {
            static MemoryEditor memEditor;
            char windowTile[256] = {};
            {
                char display[128];
                sprintf(display, _T("ImageID %d Memory Editor"), imgCtx->imageID);
                snprintf(windowTile, sizeof(windowTile), "%s##imgMemEd", display);
            }
            // Only inspect the decoded image. While loading or after a failed
            // load dataPtr points at the 320x240 checkerboard, which does not
            // match width/height, so using it would read out of bounds.
            if (!imgCtx->image.Empty() && dataPtr != nullptr)
            {
                size_t dataSize = width * height * channels;
                memEditor.DrawWindow(windowTile, dataPtr, dataSize);
                // DrawWindow's own close button only clears its internal flag;
                // mirror it so the window hides and the View menu unchecks.
                imgCtx->hexWindowOpen = memEditor.Open;
            }
            else
            {
                // No decoded data yet: still show a window so it stays closeable.
                if (ImGui::Begin(windowTile, &imgCtx->hexWindowOpen))
                    ImGui::TextUnformatted(_T("No image data"));
                ImGui::End();
            }
        }
        if (imgCtx->formatTransOpen) {
            RenderFmtTransSettingWindow(imgCtx);
        }
        if (imgCtx->denoiseOpen) {
            RenderDenoiseWindow(imgCtx);
        }
        if (imgCtx->deblurOpen) {
            RenderDeblurWindow(imgCtx);
        }
        if (imgCtx->aiOpen) {
            RenderAiWindow(imgCtx);
        }
        if (imgCtx->scaleOpen) {
            RenderScaleWindow(imgCtx);
        }
        if (imgCtx->rotateOpen) {
            RenderRotateWindow(imgCtx);
        }
        if (imgCtx->splitOpen) {
            RenderSplitWindow(imgCtx);
        }
        if (imgCtx->infoWindowOpen) {
            RenderImageInfoWindow(imgCtx);
        }

    }
}
