#ifndef YUVPROCESS_H
#define YUVPROCESS_H
#include "imageprocess.h"
#include "imagestruct.h"
#include "yuv2rgb.h"
#include <stdio.h>

class YUVProcess:public ImageOperations{
public:
    YUVProcess();
    void transferImage(TransferParamsBuffer& data) override;
    void scaleImage(ScaleParamsBuffer& data)override;
    void rotateImage(RotateParamsBuffer& data)override;
    void denoiseImage(DenoiseParamsBuffer& data)override;
    void sharpenImage(SharpenParamsBuffer& data)override;
private:
    void dumpTransferParamsBuffer(TransferParamsBuffer& data);
    void dumpScaleParamsBuffer(ScaleParamsBuffer& data);
    void dumpRotateParamsBuffer(RotateParamsBuffer& data);
    void dumpDenoiseParamsBuffer(DenoiseParamsBuffer& data);
    void dumpSharpenParamsBuffer(SharpenParamsBuffer& data);
};

#endif // YUVPROCESS_H
