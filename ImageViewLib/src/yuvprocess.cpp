#include "yuvprocess.h"

YUVProcess::YUVProcess()
{

}
void YUVProcess::transferImage(TransferParamsBuffer& data)
{
    if(data.srcData==nullptr)
    {
        printf("srcdata is null \n");
        return;
    }
    if(data.dstData==nullptr)
    {
        printf("dstdata is null \n");
        return;
    }
    if(data.srcFormat<=0 || data.srcFormat >=IMAGE_FORMAT_MAX)
    {
        printf("dstFormat is null \n");
        return;
    }
    if(data.dstFormat<=0 || data.dstFormat >=IMAGE_FORMAT_MAX)
    {
        printf("dstFormat is null \n");
        return;
    }
    if(yuv_to_rgb(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
    {
        printf("yuv to rgn transfer failed \n");
        return;
    }

}
void YUVProcess::scaleImage(ScaleParamsBuffer& data)
{

}
void YUVProcess::rotateImage(RotateParamsBuffer& data)
{

}
void YUVProcess::denoiseImage(DenoiseParamsBuffer& data)
{

}
void YUVProcess::sharpenImage(SharpenParamsBuffer& data)
{

}
