#ifndef IMAGEVIEW_APP_BATCH_CONVERT_H
#define IMAGEVIEW_APP_BATCH_CONVERT_H

// Batch format conversion mode: state, worker and ImGui panel.
//
// The batch context owns the file lists, progress flags and the conversion
// worker thread. Rendering lives entirely in batch_convert.cpp; app.cpp only
// creates/destroys the context and calls RenderBatchConvertWindow().

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "imageformat.h"

namespace Application
{
    struct BatchContext
    {
        struct BatchProStatus
        {
#define BATCH_PRO_STATUS_NONE 0xFF
#define BATCH_PRO_STATUS_FAILED -1
#define BATCH_PRO_STATUS_SUCCESS 0
            int proStatus = BATCH_PRO_STATUS_NONE;
            std::string inFile = "";
            std::string outFile = "";
        };

        // ---- Batch conversion state ----
        std::string batchInputDir = ".";
        std::string batchOutputDir = ".";

        std::vector<std::string> batchInFileList;
        std::vector<std::string> batchOutFileList;
        std::vector<BatchProStatus> batchProStatus;
        std::atomic<bool> batchRunning{ false };
        std::atomic<int> batchProgress{ 0 };  // 0-100
        std::atomic<int> batchCurrent{ 0 };
        std::atomic<int> batchTotal{ 0 };
        int batchSuccessCount = 0;
        int batchFailCount = 0;
        std::string batchLog;
        std::mutex batchLogMutex;
        std::thread batchThread;

        // YUV and RGB serial format property
        int batchInputWidth = 320;
        int batchInputHeight = 240;
        int batchInputFormat = Format::IMAGE_FORMAT_RGB24; // Format index, set at runtime
        int batchOutputWidth = 320;
        int batchOutputHeight = 240;
        int batchOutputFormat = Format::IMAGE_FORMAT_RGB24; // Format index, set at runtime

        // window ctrl ui middle value
        int lastInIdx = 0;
        int curInIdx = 0;
        // window output ui middle option
        int curOutIdx = 0;
        int lastOutIdx = 0;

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
