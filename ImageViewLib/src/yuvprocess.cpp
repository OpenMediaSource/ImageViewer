#include "yuvprocess.h"
#include "imagetransfer.h"
#include "log.h"

YUVProcess::YUVProcess()
{
    LOGD("YUV process constructor");
}
int YUVProcess::transferImage(TransferParamsBuffer& data)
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
    if(data.srcFormat<=0 || data.srcFormat >=IMAGE_FORMAT_411R)
    {
        LOGE("srcFormat is null");
        return -1;
    }
    if(data.dstFormat<=0 || data.dstFormat >=IMAGE_FORMAT_MAX)
    {
        LOGE("dstFormat is null");
        return -1;
    }
    if((!data.width) || (!data.height))
    {
        LOGE("width or height is invalid");
        return -1;
    }
    dumpTransferParamsBuffer(data);
    if(isRGBFormat(data.dstFormat)&&isYUVFormat(data.srcFormat))
    {
        if(yuv_to_rgb(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            LOGE("yuv to rgb transfer failed");
            return -1;
        }
    }
    if(isYUVFormat(data.dstFormat)&&isYUVFormat(data.srcFormat))
    {
        if(yuv_to_yuv(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            LOGE("yuv to rgb transfer failed");
            return -1;
        }
    }
    return 0;
}
int YUVProcess::scaleImage(ScaleParamsBuffer& data)
{
    return 0;

}
int YUVProcess::rotateImage(RotateParamsBuffer& data)
{
    return 0;

}
int YUVProcess::denoiseImage(DenoiseParamsBuffer& data)
{
    return 0;

}
int YUVProcess::sharpenImage(SharpenParamsBuffer& data)
{
    return 0;

}
