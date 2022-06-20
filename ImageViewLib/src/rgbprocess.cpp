#include "rgbprocess.h"

RGBProcess::RGBProcess()
{

}
void RGBProcess::transferImage(TransferParamsBuffer& data)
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
        printf("srcFormat is null \n");
        return;
    }
    if(data.dstFormat<=0 || data.dstFormat >=IMAGE_FORMAT_MAX)
    {
        printf("dstFormat is null \n");
        return;
    }
    dumpTransferParamsBuffer(data);
    if(isRGBFormat(data.srcFormat)&&isYUVFormat(data.dstFormat))
    {
        if(rgb_to_yuv(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            printf("yuv to rgn transfer failed \n");
            return;
        }
    }
    if(isRGBFormat(data.srcFormat)&&isRGBFormat(data.dstFormat))
    {
        if(rgb_to_rgb(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            printf("rgb to rgb transfer failed \n");
            return;
        }
    }
}
void RGBProcess::scaleImage(ScaleParamsBuffer& data)
{

}
void RGBProcess::rotateImage(RotateParamsBuffer& data)
{

}
void RGBProcess::denoiseImage(DenoiseParamsBuffer& data)
{

}
void RGBProcess::sharpenImage(SharpenParamsBuffer& data)
{

}
