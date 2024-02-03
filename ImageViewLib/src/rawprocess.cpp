#include "rawprocess.h"
#include "imagetransfer.h"

RawProcess::RawProcess()
{
}

int RawProcess::transferImage(TransferParamsBuffer& data)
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
    if(isRAWFormat(data.srcFormat)&&isRGBFormat(data.dstFormat))
    {
        if(raw_to_rgb(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
        {
            printf("rgb to rgb transfer failed \n");
            return -1;
        }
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

