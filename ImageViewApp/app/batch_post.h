#ifndef IMAGEVIEW_APP_BATCH_POST_H
#define IMAGEVIEW_APP_BATCH_POST_H

// Batch post-process mode — ImGui panel.
//
// The worker lives in image_job.h/.cpp (BatchPostJob). This header only holds
// the UI selector state; app.cpp creates/destroys the context and calls
// RenderBatchPostWindow().

#include <vector>

#include "image_job.h"
#include "format_scope.h"

namespace Application
{
    struct BatchPostContext
    {
        BatchPostJob job;

        // ---- UI-only selector state ----
        std::vector<int> rawFormats;
        int rawInputFormat = Format::IMAGE_FORMAT_RGB24;
        int lastInIdx = 0;
        int curInIdx = 0;
        int rawScope = FORMAT_SCOPE_RGB;
    };

    // Create a batch context and select a sensible default raw input format.
    BatchPostContext* CreateBatchPostContext(
        const std::vector<int>& supportedFormats);

    // Cancel and join a running batch, then free the context.
    void DestroyBatchPostContext(BatchPostContext*& batchCtx);

    // Render the full-screen batch post-process panel.
    void RenderBatchPostWindow(BatchPostContext* batchCtx);

} // namespace Application

#endif // IMAGEVIEW_APP_BATCH_POST_H
