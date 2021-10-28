#include "imagetrace.h"

int imageTraceFlag;

int imageTraceInit()
{
    imageTraceFlag=0;
    char* env=getenv("IMAGE_TRACE");
    if(env)
    {
     int level=atoi(env);
     if(level>0)
         imageTraceFlag=level;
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

