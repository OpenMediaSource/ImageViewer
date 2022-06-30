#ifndef GRAYPROCESS_H
#define GRAYPROCESS_H
#include "imageprocess.h"
#include "imagestruct.h"

class GrayProcess:public ImageOperations{
public:
    GrayProcess();
    int transferImage(TransferParamsBuffer& data) override;
    int scaleImage(ScaleParamsBuffer& data)override;
    int rotateImage(RotateParamsBuffer& data)override;
    int denoiseImage(DenoiseParamsBuffer& data)override;
    int sharpenImage(SharpenParamsBuffer& data)override;
};

#endif // GRAYPROCESS_H
