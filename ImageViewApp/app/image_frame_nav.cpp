#include "app_common.h"
#include "image_frame_nav.h"

namespace Application
{
    // Switch the visible native frame. Frames inside the 3-frame window are
    // swapped from the cache; a target outside it queues a fresh window load.
    // The zoom/pan state is intentionally left untouched.
    void RequestFrame(ImageContext* imgCtx, int target)
    {
        if (!imgCtx || imgCtx->frameCount <= 1)
            return;
        if (target < 0)
            target = 0;
        if (target >= imgCtx->frameCount)
            target = imgCtx->frameCount - 1;
        if (target == imgCtx->currentFrame && imgCtx->hasImageLoaded &&
            imgCtx->frameBatchStart >= 0)
        {
            return;
        }

        imgCtx->currentFrame = target;
        const int offset = target - imgCtx->frameBatchStart;
        if (imgCtx->frameBatchStart >= 0 && offset >= 0 &&
            offset < static_cast<int>(imgCtx->frameCache.size()))
        {
            const FrameSlot& slot = imgCtx->frameCache[offset];
            imgCtx->image = slot.image;
            imgCtx->oriImage = slot.oriImage;
            imgCtx->hasImageLoaded = true;
            imgCtx->textureId = GLTexture::UploadImage(imgCtx->image,
                imgCtx->textureId, &imgCtx->grayPixelBuffer, &imgCtx->dataPtr);
            return;
        }

        // Out of the cached window: clear the displayed frame and let
        // LoadImageData dispatch a new 3-frame batch centered on the target.
        imgCtx->pendingFrame = target;
        imgCtx->hasImageLoaded = false;
        imgCtx->image = Image::Mat();
        imgCtx->oriImage = Image::Mat();
        imgCtx->frameCache.clear();
        imgCtx->frameBatchStart = -1;
        if (imgCtx->isLoading)
            imgCtx->cancelLoad = true;
    }

    // Floating frame controls drawn inside the zoomable image's child region
    // (via the Zoomable overlay hook), horizontally centered at the bottom of
    // the image. Returning true suppresses zoom/pan while hovering the bar.
    bool DrawFrameOverlay(void* userData)
    {
        ImageContext* imgCtx = static_cast<ImageContext*>(userData);
        if (!imgCtx || imgCtx->frameCount <= 1)
            return false;

        const ImGuiStyle& style = ImGui::GetStyle();
        const char* prevLabel = _T("Prev Frame");
        const char* nextLabel = _T("Next Frame");
        char info[64];
        snprintf(info, sizeof(info), _T("Frame %d / %d"),
            imgCtx->currentFrame + 1, imgCtx->frameCount);

        const float groupWidth =
            ImGui::CalcTextSize(prevLabel).x + style.FramePadding.x * 2.0f +
            style.ItemSpacing.x +
            ImGui::CalcTextSize(nextLabel).x + style.FramePadding.x * 2.0f +
            style.ItemSpacing.x +
            ImGui::CalcTextSize(info).x;

        // The current window is Zoomable's "ImageRegion" child: place the bar
        // near its bottom edge and center it on the available width.
        const ImVec2 winPos = ImGui::GetWindowPos();
        const ImVec2 winSize = ImGui::GetWindowSize();
        float x = winPos.x + (winSize.x - groupWidth) * 0.5f;
        if (x < winPos.x + style.WindowPadding.x)
            x = winPos.x + style.WindowPadding.x;
        const float y = winPos.y + winSize.y - style.WindowPadding.y -
            ImGui::GetFrameHeight();

        // Translucent backing keeps the controls readable over any image.
        const ImVec2 rectMin(x - style.FramePadding.x,
            y - style.FramePadding.y);
        const ImVec2 rectMax(x + groupWidth + style.FramePadding.x,
            y + ImGui::GetFrameHeight() + style.FramePadding.y);
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        drawList->AddRectFilled(rectMin, rectMax,
            IM_COL32(0, 0, 0, 120), style.FrameRounding);

        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::BeginGroup();
        const int lastFrame = imgCtx->frameCount - 1;
        ImGui::BeginDisabled(imgCtx->currentFrame <= 0);
        if (ImGui::Button(prevLabel))
            RequestFrame(imgCtx, imgCtx->currentFrame - 1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(imgCtx->currentFrame >= lastFrame);
        if (ImGui::Button(nextLabel))
            RequestFrame(imgCtx, imgCtx->currentFrame + 1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextUnformatted(info);
        ImGui::EndGroup();
        // Groups do not take part in hover-id tracking, so test the bar's
        // screen rect directly to suppress zoom/pan over the controls.
        return ImGui::IsMouseHoveringRect(rectMin, rectMax);
    }
}
