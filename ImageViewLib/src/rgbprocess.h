#ifndef RGBPROCESS_H
#define RGBPROCESS_H
#include "imageprocess.h"
#include "imagestruct.h"
#include "rgb2yuv.h"
#include <stdio.h>

class RGBProcess:public ImageOperations{
public:
    RGBProcess();
    int transferImage(TransferParamsBuffer& data) override;
    int scaleImage(ScaleParamsBuffer& data)override;
    int rotateImage(RotateParamsBuffer& data)override;
    int denoiseImage(DenoiseParamsBuffer& data)override;
    int sharpenImage(SharpenParamsBuffer& data)override;
};
#endif // RGBPROCESS_H
