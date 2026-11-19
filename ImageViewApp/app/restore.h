#ifndef IMAGEVIEW_APP_RESTORE_H
#define IMAGEVIEW_APP_RESTORE_H

// Anime4K Restore mode — ImGui panel for single-image restore enhancement.
//
// Business state and the worker live in restore_job.h/.cpp. This header holds
// the UI selector state only; app.cpp creates/destroys the context and calls
// RenderRestoreWindow().

#include <string>
#include <vector>

#include "restore_job.h"
#include "format_scope.h"

namespace Application
{
    struct RestoreContext
    {
        RestoreJob job;

        std::vector<int> supportedFormats;
        std::vector<int> writableFormats;

        // Output format selector: 0 = "same as source", then writableFormats.
        static constexpr int kSameFormatIdx = 0;
        int curFormatIdx = kSameFormatIdx;
        int formatScope = FORMAT_SCOPE_NORMAL;

        // Selected restore preset (index into the panel's preset table).
        int presetIdx = 0;

        // Probe info of the selected input image (refreshed on selection).
        bool haveSourceInfo = false;
        int srcW = 0;
        int srcH = 0;
        int srcFormat = 0;
        std::string sourceError;

        void ProbeSourceInfo();
        int OutputFormat() const;
    };

    // Create the UI context; extends the supported formats to a file filter.
    RestoreContext* CreateRestoreContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats);

    // Cancel and join the worker, reset the global Anime4K config, free it.
    void DestroyRestoreContext(RestoreContext*& ctx);

    // Render the full-screen restore panel.
    void RenderRestoreWindow(RestoreContext* ctx);

} // namespace Application

#endif // IMAGEVIEW_APP_RESTORE_H
