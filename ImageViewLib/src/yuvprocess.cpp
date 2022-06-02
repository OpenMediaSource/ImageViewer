#include "yuvprocess.h"
#include "log.h"

YUVProcess::YUVProcess()
{
    LOGD("YUV process constructor");
}
void YUVProcess::dumpTransferParamsBuffer(TransferParamsBuffer& data)
{
    LOGD("TransferParamsBuffer::width is %d",data.width);
    LOGD("TransferParamsBuffer::height is %d",data.height);
    LOGD("TransferParamsBuffer::srcFormat is %s",mapFormatToString(data.srcFormat).c_str());
    LOGD("TransferParamsBuffer::dstFormat is %s",mapFormatToString(data.dstFormat).c_str());
}
void YUVProcess::dumpScaleParamsBuffer(ScaleParamsBuffer& data)
{

}
void YUVProcess::dumpRotateParamsBuffer(RotateParamsBuffer& data)
{

}
void YUVProcess::dumpDenoiseParamsBuffer(DenoiseParamsBuffer& data)
{

}
void YUVProcess::dumpSharpenParamsBuffer(SharpenParamsBuffer& data)
{

}
void YUVProcess::transferImage(TransferParamsBuffer& data)
{
    if(data.srcData==nullptr)
    {
        LOGE("srcdata is null");
        return;
    }
    if(data.dstData==nullptr)
    {
        LOGE("dstdata is null");
        return;
    }
    if(data.srcFormat<=0 || data.srcFormat >=IMAGE_FORMAT_411R)
    {
        LOGE("srcFormat is null");
        return;
    }
    if(data.dstFormat<=0 || data.dstFormat >=IMAGE_FORMAT_MAX)
    {
        LOGE("dstFormat is null");
        return;
    }
    if((!data.width) || (!data.height))
    {
        LOGE("width or height is invalid");
        return;
    }
    dumpTransferParamsBuffer(data);
    if(yuv_to_rgb(data.srcData,data.srcFormat,data.dstData,data.dstFormat,data.width,data.height))
    {
        LOGE("yuv to rgn transfer failed");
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
