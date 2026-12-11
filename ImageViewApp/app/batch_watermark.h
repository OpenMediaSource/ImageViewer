#ifndef IMAGEVIEW_APP_BATCH_WATERMARK_H
#define IMAGEVIEW_APP_BATCH_WATERMARK_H

#include <string>
#include <vector>

#include "watermark_job.h"

namespace Application
{
    struct BatchWatermarkContext
    {
        BatchWatermarkJob job;
        std::vector<int> supportedFormats;
        std::vector<int> writableFormats;
        char textBuf[129] = {};
        bool pluginWatermarkAvailable = false;
        std::string availabilityMessage;
    };

    BatchWatermarkContext* CreateBatchWatermarkContext(
        const std::vector<int>& supportedFormats,
        const std::vector<int>& writableFormats,
        const std::string& defaultInputDir);

    void DestroyBatchWatermarkContext(BatchWatermarkContext*& batchCtx);

    void RenderBatchWatermarkWindow(BatchWatermarkContext* batchCtx);

} // namespace Application

#endif // IMAGEVIEW_APP_BATCH_WATERMARK_H
