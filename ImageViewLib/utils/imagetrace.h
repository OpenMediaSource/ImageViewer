#ifndef IMAGETRACE_H
#define IMAGETRACE_H
#include <memory>
#include <iostream>
#include <fstream>
#include "log.h"


#ifdef LOG_TAG
#undef LOG_TAG
#define LOG_TAG "IMAGE_TRACE"
#endif


extern int g_imageTraceFlag;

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
         logFile_="trace.log";
         paramsFile_="params.log";
         imageFile_="image.bin";
         bufFile_="buffer.log";
         perfFile_="performance.log";
         refCount_=0;
    }
    ~TraceContext()
    {
         if(logFileFd_.is_open())logFileFd_.close();
         if(imageFileFd_.is_open())imageFileFd_.close();
         if(bufFileFd_.is_open())bufFileFd_.close();
         if(paramsFileFd_.is_open())paramsFileFd_.close();
         if(perfFileFd_.is_open())perfFileFd_.close();
    }
    std::string logFile_;
    std::string imageFile_;
    std::string bufFile_;
    std::string paramsFile_;
    std::string perfFile_;
    std::ofstream logFileFd_;
    std::ofstream  imageFileFd_;
    std::ofstream  bufFileFd_;
    std::ofstream  paramsFileFd_;
    std::ofstream  perfFileFd_;
    int  refCount_;
};

class FuncPerformance
{
public:
    FuncPerformance(){}
    ~FuncPerformance(){}
    unsigned long startTime_,stopTime_;
    int count_;
};


#define IMAGE_TRACE_FLAG_LOG             0x1
#define IMAGE_TRACE_FLAG_PARAMS         (0x1<<1)
#define IMAGE_TRACE_FLAG_BUFDATA        (0x1<<2)
#define IMAGE_TRACE_FLAG_IMGDATA        (0x1<<3)
#define IMAGE_TRACE_FLAG_PERFORMANCE    (0x1<<4)


#define IMAGE_TRACE_LOG(traceFunc,...)            \
    do{                                             \
    if (g_imageTraceFlag &IMAGE_TRACE_FLAG_LOG){    \
        traceFunc(__VA_ARGS__);                \
      }                                           \
    }while(0);

#define IMAGE_TRACE_PARAMS(traceFunc,...)            \
    do{                                             \
    if (g_imageTraceFlag &IMAGE_TRACE_FLAG_PARAMS){    \
        traceFunc(__VA_ARGS__);                \
      }                                           \
    }while(0);

#define IMAGE_TRACE_BUFFER(traceFunc,...)            \
    do{                                             \
    if (g_imageTraceFlag &IMAGE_TRACE_FLAG_BUFDATA){    \
    traceFunc(__VA_ARGS__);                \
      }                                           \
    }while(0);

#define IMAGE_TRACE_IMAGE(traceFunc,...)            \
    do{                                             \
    if (g_imageTraceFlag &IMAGE_TRACE_FLAG_IMGDATA){  \
        traceFunc(__VA_ARGS__);                         \
     }                                                \
    }while(0);


//trace performance is different from other trace func
#define IMAGE_TRACE_PERFORMANCE(traceFunc,type,...)        \
    do{                                             \
    if (g_imageTraceFlag &IMAGE_TRACE_FLAG_PERFORMANCE) {     \
        uint64_t start,stop;        \
        start=GetCurrentTime();\
        traceFunc(__VA_ARGS__);                \
        stop=GetCurrentTime();\
      }                                           \
    }while(0);





int ImageTraceInit();



#endif // IMAGETRACE_H


