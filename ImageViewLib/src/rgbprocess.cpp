#include "rgbprocess.h"
#include "imagetransfer.h"

RGBProcess::RGBProcess()
{

}
int RGBProcess::transferImage(TransferParamsBuffer& data)
{
    if(data.srcData==nullptr)
    {
        LOGE("srcdata is null");
        return -1;
    }
    if(data.dstData==nullptr)
    {
        LOGE("dstdata is null");
        return -1;
    }
    if(data.srcFormat<=0 || data.srcFormat >=IMAGE_FORMAT_MAX)
    {
        LOGE("srcFormat is null");
        return -1;
    }
    if(data.dstFormat<=0 || data.dstFormat >=IMAGE_FORMAT_MAX)
    {
        LOGE("dstFormat is null");
        return -1;
    }
    dumpTransferParamsBuffer(data);
    if(isRGBFormat(data.srcFormat)&&isYUVFormat(data.dstFormat))
    {
        if(rgb_to_yuv(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            LOGE("yuv to rgb transfer failed");
            return -1;
        }
    }
    else if(isRGBFormat(data.srcFormat)&&isRGBFormat(data.dstFormat))
    {
        if(rgb_to_rgb(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            LOGE("rgb to rgb transfer failed");
            return -1;
        }
    }
    else if(isRGBFormat(data.srcFormat)&&isRAWFormat(data.dstFormat))
    {
        if(rgb_to_raw(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            LOGE("rgb to raw transfer failed");
            return -1;
        }
    }
    else
    {
        LOGE("transfer src format %s to dst format %s not supported",
            mapFormatToString(data.srcFormat).c_str(),mapFormatToString(data.dstFormat).c_str());
        return -1;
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
