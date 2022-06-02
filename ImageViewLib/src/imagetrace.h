#ifndef IMAGETRACE_H
#define IMAGETRACE_H
#include <memory>
#include <iostream>
#include <fstream>
#include "log.h"
#include "imagestruct.h"
#include "imagehander.h"


#ifdef LOG_TAG
#undef LOG_TAG
#define LOG_TAG "IMAGE_TRACE"
#endif


extern int imageTraceFlag;

typedef enum{
    IMAGE_PROCESS_FUNC,
    IMAGE_TRANSFER_FUNC,
    IMAGE_SCALE_FUNC,
    IMAGE_ROTATION_FUNC,
    IMAGE_DENOISE_FUNC,
    IMAGE_SHARPEN_FUNC,
    IMAGE_FUNC_MAX
}ImgFunction;

class TraceContext {
public:
    TraceContext()
    {
         logFile="trace.log";
         paramsFile="params.log";
         imageFile="image.bin";
         bufFile="buffer.log";
         perfFile="performance.log";
         refCount=0;
    }
    ~TraceContext()
    {
         if(logFileFd.is_open())logFileFd.close();
         if(imageFileFd.is_open())imageFileFd.close();
         if(bufFileFd.is_open())bufFileFd.close();
         if(paramsFileFd.is_open())paramsFileFd.close();
         if(perfFileFd.is_open())perfFileFd.close();
    }
    std::string logFile;
    std::string imageFile;
    std::string bufFile;
    std::string paramsFile;
    std::string perfFile;
    std::ofstream logFileFd;
    std::ofstream  imageFileFd;
    std::ofstream  bufFileFd;
    std::ofstream  paramsFileFd;
    std::ofstream  perfFileFd;
    int  refCount;
};

class FuncPerformance
{
public:
    FuncPerformance(){}
    ~FuncPerformance(){}
    unsigned long startTime,stopTime;
    int count;
};


#define IMAGE_TRACE_FLAG_LOG             0x1
#define IAMGE_TRACE_FLAG_PARAMS         (0x1<<1)
#define IAMGE_TRACE_FLAG_BUFDATA        (0x1<<2)
#define IAMGE_TRACE_FLAG_IMGDATA        (0x1<<3)
#define IAMGE_TRACE_FLAG_PERFORMANCE    (0x1<<4)


#define IMAGE_TRACE_LOG(traceFunc,...)            \
    do{                                             \
    if (imageTraceFlag &IMAGE_TRACE_FLAG_LOG){    \
        traceFunc(__VA_ARGS__);                \
      }                                           \
    }while(0);

#define IMAGE_TRACE_PARAMS(traceFunc,...)            \
    do{                                             \
    if (imageTraceFlag &IMAGE_TRACE_FLAG_PARAMS){    \
        traceFunc(__VA_ARGS__);                \
      }                                           \
    }while(0);

#define IMAGE_TRACE_BUFFER(traceFunc,...)            \
    do{                                             \
    if (imageTraceFlag &IAMGE_TRACE_FLAG_BUFDATA){    \
    traceFunc(__VA_ARGS__);                \
      }                                           \
    }while(0);

#define IMAGE_TRACE_IMAGE(traceFunc,...)            \
    do{                                             \
    if (imageTraceFlag &IAMGE_TRACE_FLAG_IMGDATA){  \
        traceFunc(__VA_ARGS__);                         \
     }                                                \
    }while(0);


//trace performance is different from other trace func
#define IMAGE_TRACE_PERFORMANCE(traceFunc,type,...)        \
    do{                                             \
    if (imageTraceFlag &IAMGE_TRACE_FLAG_PERFORMANCE) {     \
        uint64_t start,stop;        \
        start=getCurrentTime();\
        traceFunc(__VA_ARGS__);                \
        stop=getCurrentTime();\
      }                                           \
    }while(0);





int imageTraceInit();
int imageTraceProcessImage(ProcessParamsBuffer buffer);
int imageTraceTransferImage(TransferParamsBuffer buffer);
int imageTraceScaleImage(ScaleParamsBuffer buffer);
int imageTraceRotateImage(RotateParamsBuffer buffer);
int imageTraceDenoiseImage(DenoiseParamsBuffer buffer);
int imageTraceSharpenImage(SharpenParamsBuffer buffer);
int imageTraceFuncPerformance(FuncPerformance buffer);



#endif // IMAGETRACE_H


