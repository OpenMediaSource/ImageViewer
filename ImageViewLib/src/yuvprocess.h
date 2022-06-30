#ifndef YUVPROCESS_H
#define YUVPROCESS_H
#include "imageprocess.h"
#include "imagestruct.h"
#include "yuv2rgb.h"
#include <stdio.h>

class YUVProcess:public ImageOperations{
public:
    YUVProcess();
    int transferImage(TransferParamsBuffer& data) override;
    int scaleImage(ScaleParamsBuffer& data)override;
    int rotateImage(RotateParamsBuffer& data)override;
    int denoiseImage(DenoiseParamsBuffer& data)override;
    int sharpenImage(SharpenParamsBuffer& data)override;
};

#endif // YUVPROCESS_H
