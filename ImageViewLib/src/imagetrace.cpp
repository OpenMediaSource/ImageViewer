#include "imagetrace.h"

int imageTraceFlag;
TraceContext traceContext;

int imageTraceInit()
{
    imageTraceFlag=0;
    char* env=getenv("IMAGE_TRACE_LOG");
    if(env)
    {
     traceContext.logFile=std::string(env);
     imageTraceFlag |=IMAGE_TRACE_FLAG_LOG;
    }
    env=getenv("TRACE_PARAMS");
    if(env)
    {
     traceContext.paramsFile=std::string(env);
     imageTraceFlag |=IAMGE_TRACE_FLAG_PARAMS;
    }
    env=getenv("TRACE_BUFFER");
    if(env)
    {
     traceContext.bufFile=std::string(env);
     imageTraceFlag |=IAMGE_TRACE_FLAG_BUFDATA;
    }
    env=getenv("TRACE_IMAGE");
    if(env)
    {
     traceContext.imageFile=std::string(env);
     imageTraceFlag |=IAMGE_TRACE_FLAG_IMGDATA;
    }
    return 0;
}
int imageTraceProcessImage(ProcessParamsBuffer buffer){


}
int imageTraceTransferImage(TransferParamsBuffer buffer){

}
int imageTraceScaleImage(ScaleParamsBuffer buffer){

}
int imageTraceRotateImage(RotateParamsBuffer buffer){

}
int imageTraceDenoiseImage(DenoiseParamsBuffer buffer){

}
int imageTraceSharpenImage(SharpenParamsBuffer buffer){

}

