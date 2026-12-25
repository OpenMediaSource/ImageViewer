#ifndef IMAGEVIEWER_APP_AI_WINDOW_H
#define IMAGEVIEWER_APP_AI_WINDOW_H

namespace Application
{
    struct ImageContext;

    // Operation > AI panel: picks the model, the grid and the output, then
    // drives AiJob. Rendered from image_window.cpp next to the other panels.
    void RenderAiWindow(ImageContext* imgCtx);

} // namespace Application

#endif // IMAGEVIEWER_APP_AI_WINDOW_H
