#ifndef IMAGETRACE_H
#define IMAGETRACE_H
#include <memory>
#include <iostream>
#include "log.h"
#include "imagestruct.h"
#include "imagehander.h"


#ifdef __cplusplus
extern "C" {
#endif

#ifdef LOG_TAG
#undef LOG_TAG
#define LOG_TAG "IMAGE_TRACE"
#endif


extern int imageTraceFlag;
class TraceContext {
public:
    TraceContext()
    {
         logFile="trace.log";
         paramsFile="params.log";
         imageFile="image.bin";
         bufFile="buffer.log";
         refCount=0;
    }
    string logFile;
    string imageFile;
    string bufFile;
    string paramsFile;
    int refCount;
};


#define IMAGE_TRACE_FLAG_LOG             0x1
#define IAMGE_TRACE_FLAG_PARAMS         0x2
#define IAMGE_TRACE_FLAG_BUFDATA        0x4
#define IAMGE_TRACE_FLAG_IMGDATA        0x8



#define IMAGE_TRACE_LOG(traceFunc,...)            \
    if (imageTraceFlag &IMAGE_TRACE_FLAG_LOG){    \
        traceFunc(__VA_ARGS__);                \
    }

#define IMAGE_TRACE_PARAMS(traceFunc,...)            \
    if (imageTraceFlag &IMAGE_TRACE_FLAG_PARAMS){    \
        traceFunc(__VA_ARGS__);                \
    }

#define IMAGE_TRACE_BUFFER(traceFunc,...)            \
    if (imageTraceFlag &IAMGE_TRACE_FLAG_BUFDATA){    \
        traceFunc(__VA_ARGS__);                \
    }

#define IMAGE_TRACE_IMAGE(traceFunc,...)            \
    if (imageTraceFlag &IAMGE_TRACE_FLAG_IMGDATA){    \
        traceFunc(__VA_ARGS__);                \
    }

#define IMAGE_TRACE_ALL(traceFunc,...)            \
    if (imageTraceFlag) {                        \
        traceFunc(__VA_ARGS__);                \
    }




int imageTraceInit();
int imageTraceProcessImage(ProcessParamsBuffer buffer);
int imageTraceTransferImage(TransferParamsBuffer buffer);
int imageTraceScaleImage(ScaleParamsBuffer buffer);
int imageTraceRotateImage(RotateParamsBuffer buffer);
int imageTraceDenoiseImage(DenoiseParamsBuffer buffer);
int imageTraceSharpenImage(SharpenParamsBuffer buffer);




#ifdef __cplusplus
}
#endif

#endif // IMAGETRACE_H


