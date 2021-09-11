#ifndef RGBPROCESS_H
#define RGBPROCESS_H
#include "imageprocess.h"
#include "imagestruct.h"
#include "rgb2yuv.h"
#include <stdio.h>

class RGBProcess:public ImageOperations{
public:
    RGBProcess();
    void transferImage(TransferParamsBuffer& data) override;
    void scaleImage(ScaleParamsBuffer& data)override;
    void rotateImage(RotateParamsBuffer& data)override;
    void denoiseImage(DenoiseParamsBuffer& data)override;
    void sharpenImage(SharpenParamsBuffer& data)override;
};
#endif // RGBPROCESS_H
