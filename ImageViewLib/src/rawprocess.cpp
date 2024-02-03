#include "rawprocess.h"
#include "imagetransfer.h"
#include "log.h"

RawProcess::RawProcess()
{
}

int RawProcess::transferImage(TransferParamsBuffer& data)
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
    if(isRAWFormat(data.srcFormat)&&isRGBFormat(data.dstFormat))
    {
        if(raw_to_rgb(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            LOGE("rgb to rgb transfer failed");
            return -1;
        }
    }
    else if(isRAWFormat(data.srcFormat)&&isRAWFormat(data.dstFormat))
    {
        if(raw_to_raw(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            LOGE("rgb to rgb transfer failed");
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
int RawProcess::scaleImage(ScaleParamsBuffer& data)
{
    return 0;

}
int RawProcess::rotateImage(RotateParamsBuffer& data)
{
    return 0;

}
int RawProcess::denoiseImage(DenoiseParamsBuffer& data)
{
    return 0;

}
int RawProcess::sharpenImage(SharpenParamsBuffer& data)
{
    return 0;
}

