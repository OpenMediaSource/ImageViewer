#ifndef IMAGEVIEWER_APP_IMAGE_SETTINGS_H
#define IMAGEVIEWER_APP_IMAGE_SETTINGS_H

namespace Application
{
    struct ImageContext;

    void QueueManualSettingsPrompt(ImageContext* imgCtx);
    void RemoveManualSettingsPrompt(ImageContext* imgCtx);
    bool ShouldRenderManualSettingsPrompt(const ImageContext* imgCtx);
    void RenderManualSettingsPrompt();
    void ApplyManualImageSettings(ImageContext* imgCtx);
    void RenderImageSettingMenu(ImageContext* imgCtx);
}

#endif
