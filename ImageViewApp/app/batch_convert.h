#ifndef IMAGEVIEW_APP_BATCH_CONVERT_H
#define IMAGEVIEW_APP_BATCH_CONVERT_H

// Batch format conversion mode — ImGui panel.
//
// All business state and the worker live in image_job.h/.cpp. This header only
// holds the UI selector state; app.cpp creates/destroys the context and calls
// RenderBatchConvertWindow().

#include <vector>

#include "image_job.h"
#include "format_scope.h"

namespace Application
{
    struct BatchContext
    {
        BatchConvertJob job;

        // ---- UI-only selector state ----
        int lastInIdx = 0;
        int curInIdx = 0;
        int curOutIdx = 0;
        int lastOutIdx = 0;
        int inScope = FORMAT_SCOPE_NORMAL;
        int outScope = FORMAT_SCOPE_NORMAL;

        // supportedFormats == decodable (input); writableFormats == encodable
        // (output). The output dropdown must only list writableFormats.
        std::vector<int> supportedFormats;
        std::vector<int> writableFormats;
    };

    // Create a batch context and point its input/output indices at the first
    // mutually supported format. Returns a heap-allocated context.
    BatchContext* CreateBatchContext(const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats);

    // Cancel and join a running conversion, then free the context.
    void DestroyBatchContext(BatchContext*& batchCtx);

    // Render the full-screen batch conversion panel.
    void RenderBatchConvertWindow(BatchContext* batchCtx);

} // namespace Application

#endif // IMAGEVIEW_APP_BATCH_CONVERT_H
