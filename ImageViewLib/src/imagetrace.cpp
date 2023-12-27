#include "imagetrace.h"

int imageTraceFlag;
TraceContext traceContext;
FuncPerformance funcPerformance;
int imageTraceInit()
{
    imageTraceFlag=0;
    char* env=getenv("TRACE_LOG");
    if(env)
    {
     traceContext.logFile=std::string(env);
     traceContext.logFileFd=std::ofstream(traceContext.logFile);
     imageTraceFlag |=IMAGE_TRACE_FLAG_LOG;
    }
    env=getenv("TRACE_PARAMS");
    if(env)
    {
     traceContext.paramsFile=std::string(env);
     traceContext.paramsFileFd=std::ofstream(traceContext.paramsFile);
     imageTraceFlag |=IAMGE_TRACE_FLAG_PARAMS;
    }
    env=getenv("TRACE_BUFFER");
    if(env)
    {
     traceContext.bufFile=std::string(env);
     traceContext.bufFileFd=std::ofstream(traceContext.bufFile);
     imageTraceFlag |=IAMGE_TRACE_FLAG_BUFDATA;
    }
    env=getenv("TRACE_IMAGE");
    if(env)
    {
     traceContext.imageFile=std::string(env);
     traceContext.imageFileFd=std::ofstream(traceContext.imageFile);
     imageTraceFlag |=IAMGE_TRACE_FLAG_IMGDATA;
    }
    env=getenv("TRACE_PERFORMANCE");
    if(env)
    {
     traceContext.perfFile=std::string(env);
     traceContext.perfFileFd=std::ofstream(traceContext.perfFile);
     imageTraceFlag |=IAMGE_TRACE_FLAG_PERFORMANCE;
    }
    return 0;
}

#define TOSTR(enumCase) case enumCase: return #enumCase

const char *imageFuncStr(ImgFunction func)
{
    switch (func) {
    TOSTR(IMAGE_PROCESS_FUNC);
    TOSTR(IMAGE_TRANSFER_FUNC);
    TOSTR(IMAGE_SCALE_FUNC);
    TOSTR(IMAGE_ROTATION_FUNC);
    TOSTR(IMAGE_DENOISE_FUNC);
    TOSTR(IMAGE_SHARPEN_FUNC);
    default: break;
    }
    return "<unknown func>";
}

int imageTraceProcessImage(ProcessParamsBuffer buffer){
    if(imageTraceFlag |IMAGE_TRACE_FLAG_LOG)
    {

    }
    if(imageTraceFlag |IAMGE_TRACE_FLAG_PARAMS)
    {

    }
    if(imageTraceFlag |IAMGE_TRACE_FLAG_BUFDATA)
    {

    }
    if(imageTraceFlag |IAMGE_TRACE_FLAG_IMGDATA)
    {

    }
    if(imageTraceFlag |IAMGE_TRACE_FLAG_PERFORMANCE)
    {

    }
    return 0;
}
int imageTraceTransferImage(TransferParamsBuffer buffer){

    return 0;
}
int imageTraceScaleImage(ScaleParamsBuffer buffer){
    return 0;
}
int imageTraceRotateImage(RotateParamsBuffer buffer){
    return 0;

}
int imageTraceDenoiseImage(DenoiseParamsBuffer buffer){
    return 0;

}
int imageTraceSharpenImage(SharpenParamsBuffer buffer){
    return 0;
}

