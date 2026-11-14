#ifndef IMAGEVIEW_APP_HDR2SDR_H
#define IMAGEVIEW_APP_HDR2SDR_H

#include <string>
#include <vector>

#include "hdr2sdr_job.h"

namespace Application
{
    struct Hdr2SdrContext
    {
        Hdr2SdrJob job;

        std::vector<int> supportedFormats;
        std::vector<int> writableFormats;

        bool toneMapAvailable = false;
        bool outputAvailable = false;

        bool haveSourceInfo = false;
        int srcW = 0;
        int srcH = 0;
        int srcFormat = 0;
        std::string sourceError;

        void ProbeSourceInfo();
    };

    Hdr2SdrContext* CreateHdr2SdrContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats);

    void DestroyHdr2SdrContext(Hdr2SdrContext*& ctx);

    void RenderHdr2SdrWindow(Hdr2SdrContext* ctx);

} // namespace Application

#endif // IMAGEVIEW_APP_HDR2SDR_H
