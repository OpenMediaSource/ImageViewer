#ifndef IMAGEVIEW_APP_BATCH_SCALE_H
#define IMAGEVIEW_APP_BATCH_SCALE_H

// Batch image scaling mode — ImGui panel.
//
// All business state and the worker live in image_job.h/.cpp. This header only
// holds the UI selector state; app.cpp creates/destroys the context and calls
// RenderBatchScaleWindow().

#include <vector>

#include "image_job.h"
#include "format_scope.h"

namespace Application
{
    struct BatchScaleContext
    {
        BatchScaleJob job;

        // ---- UI-only selector state ----
        std::vector<int> supportedFormats;
        std::vector<int> rawFormats;
        int rawInputFormat = Format::IMAGE_FORMAT_RGB24;
        int lastInIdx = 0;
        int curInIdx = 0;
        int rawScope = FORMAT_SCOPE_RGB;
        int scaleFactorIndex = 0;
    };

    // Create a batch context and select a sensible default raw input format.
    BatchScaleContext* CreateBatchScaleContext(
        const std::vector<int>& supportedFormats);

    // Cancel and join a running batch, then free the context.
    void DestroyBatchScaleContext(BatchScaleContext*& batchCtx);

    // Render the full-screen batch scaling panel.
    void RenderBatchScaleWindow(BatchScaleContext* batchCtx);

} // namespace Application

#endif // IMAGEVIEW_APP_BATCH_SCALE_H
