#ifndef IMAGEVIEW_APP_BATCH_RENAME_H
#define IMAGEVIEW_APP_BATCH_RENAME_H

// Batch rename mode - ImGui panel.
//
// Planning and the worker live in rename_job.h/.cpp. This header only holds
// the UI context; app.cpp creates/destroys it and calls
// RenderBatchRenameWindow().

#include <string>
#include <vector>

#include "rename_job.h"

namespace Application
{
    struct AppContext;

    struct BatchRenameContext
    {
        BatchRenameJob job;
        std::vector<int> supportedFormats;
    };

    BatchRenameContext* CreateBatchRenameContext(
        const std::vector<int>& supportedFormats,
        const std::string& defaultInputDir);

    // Cancel and join a running batch, then free the context.
    void DestroyBatchRenameContext(BatchRenameContext*& batchCtx);

    // Render the full-screen batch rename panel. appCtx is used once after a
    // successful run to keep open image paths and recent files in sync.
    void RenderBatchRenameWindow(BatchRenameContext* batchCtx,
        AppContext* appCtx);

} // namespace Application

#endif // IMAGEVIEW_APP_BATCH_RENAME_H
