#ifndef IMAGEVIEWER_APP_IMAGE_FRAME_NAV_H
#define IMAGEVIEWER_APP_IMAGE_FRAME_NAV_H

namespace Application
{
    struct ImageContext;

    void RequestFrame(ImageContext* imgCtx, int target);
    bool DrawFrameOverlay(void* userData);
}

#endif
