#include "rgbprocess.h"
#include "imagetransfer.h"

RGBProcess::RGBProcess()
{

}
int RGBProcess::transferImage(TransferParamsBuffer& data)
{
    if(data.srcData==nullptr)
    {
        printf("srcdata is null \n");
        return -1;
    }
    if(data.dstData==nullptr)
    {
        printf("dstdata is null \n");
        return -1;
    }
    if(data.srcFormat<=0 || data.srcFormat >=IMAGE_FORMAT_MAX)
    {
        printf("srcFormat is null \n");
        return -1;
    }
    if(data.dstFormat<=0 || data.dstFormat >=IMAGE_FORMAT_MAX)
    {
        printf("dstFormat is null \n");
        return -1;
    }
    dumpTransferParamsBuffer(data);
    if(isRGBFormat(data.srcFormat)&&isYUVFormat(data.dstFormat))
    {
        if(rgb_to_yuv(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            printf("yuv to rgn transfer failed \n");
            return -1;
        }
    }
    if(isRGBFormat(data.srcFormat)&&isRGBFormat(data.dstFormat))
    {
        if(rgb_to_rgb(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            printf("rgb to rgb transfer failed \n");
            return -1;
        }
    }
    return 0;
}
int RGBProcess::scaleImage(ScaleParamsBuffer& data)
{
    return 0;

}
int RGBProcess::rotateImage(RotateParamsBuffer& data)
{
    return 0;

}
int RGBProcess::denoiseImage(DenoiseParamsBuffer& data)
{
    return 0;

}
int RGBProcess::sharpenImage(SharpenParamsBuffer& data)
{
    return 0;

}
