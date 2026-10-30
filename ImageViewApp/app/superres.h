#ifndef IMAGEVIEW_APP_SUPERRES_H
#define IMAGEVIEW_APP_SUPERRES_H

// Super Resolution mode — ImGui panel for single-image Anime4K upscaling.
//
// Business state and the worker live in superres_job.h/.cpp. This header holds
// the UI selector state only; app.cpp creates/destroys the context and calls
// RenderSuperResWindow().

#include <string>
#include <vector>

#include "superres_job.h"

namespace Application
{
    struct SuperResContext
    {
        SuperResJob job;

        std::vector<int> supportedFormats;
        std::vector<int> writableFormats;
        // File-dialog filter string built from the supported formats
        // (".jpg,.png,..." style), empty fallback means ".*".
        std::string inputFilter;

        // Output format selector: 0 = "same as source", then writableFormats.
        static constexpr int kSameFormatIdx = 0;
        int curFormatIdx = kSameFormatIdx;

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
    SuperResContext* CreateSuperResContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats);

    // Cancel and join the worker, reset the global Anime4K config, free it.
    void DestroySuperResContext(SuperResContext*& ctx);

    // Render the full-screen super-resolution panel.
    void RenderSuperResWindow(SuperResContext* ctx);

} // namespace Application

#endif // IMAGEVIEW_APP_SUPERRES_H
