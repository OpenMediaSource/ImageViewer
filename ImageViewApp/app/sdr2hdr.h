#ifndef IMAGEVIEW_APP_SDR2HDR_H
#define IMAGEVIEW_APP_SDR2HDR_H

// SDR to HDR10 mode - ImGui panel for single-image HDR conversion.
//
// Business state and the worker live in sdr2hdr_job.h/.cpp. This header holds the
// UI selector state only; app.cpp creates/destroys the context and calls
// RenderSdr2HdrWindow().

#include <string>
#include <vector>

#include "sdr2hdr_job.h"

namespace Application
{
    struct Sdr2HdrContext
    {
        Sdr2HdrJob job;

        std::vector<int> supportedFormats;
        std::vector<int> writableFormats;

        // Cached capability checks (queried once when the context is created).
        bool hdrAvailable = false;
        bool avifAvailable = false;

        // Probe info of the selected input image (refreshed on selection).
        bool haveSourceInfo = false;
        int srcW = 0;
        int srcH = 0;
        int srcFormat = 0;
        std::string sourceError;

        void ProbeSourceInfo();
    };

    // Create the UI context.
    Sdr2HdrContext* CreateSdr2HdrContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats);

    // Cancel and join the worker, reset the global HDR config, free it.
    void DestroySdr2HdrContext(Sdr2HdrContext*& ctx);

    // Render the full-screen SDR to HDR panel.
    void RenderSdr2HdrWindow(Sdr2HdrContext* ctx);

} // namespace Application

#endif // IMAGEVIEW_APP_SDR2HDR_H
