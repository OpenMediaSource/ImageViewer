#ifndef IMAGEPROCESS_H
#define IMAGEPROCESS_H
#include "imagestruct.h"
#include "imageutils.h"
#include "log.h"

class ImageOperations {
public:
    ImageOperations(){};
    virtual void transferImage(TransferParamsBuffer& data){};
    virtual void scaleImage(ScaleParamsBuffer& data){};
    virtual void rotateImage(RotateParamsBuffer& data){};
    virtual void denoiseImage(DenoiseParamsBuffer& data){};
    virtual void sharpenImage(SharpenParamsBuffer& data){};
protected:
    void dumpTransferParamsBuffer(TransferParamsBuffer& data)
    {
        LOGD("TransferParamsBuffer::width is %d",data.width);
        LOGD("TransferParamsBuffer::height is %d",data.height);
        LOGD("TransferParamsBuffer::srcFormat is %s",mapFormatToString(data.srcFormat).c_str());
        LOGD("TransferParamsBuffer::dstFormat is %s",mapFormatToString(data.dstFormat).c_str());
    };
    void dumpScaleParamsBuffer(ScaleParamsBuffer& data)
    {

    };
    void dumpRotateParamsBuffer(RotateParamsBuffer& data)
    {

    };
    void dumpDenoiseParamsBuffer(DenoiseParamsBuffer& data)
    {

    };
    void dumpSharpenParamsBuffer(SharpenParamsBuffer& data)
    {

    };
};

#endif // IMAGEPROCESS_H
