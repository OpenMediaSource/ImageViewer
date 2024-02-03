#ifndef RAWPROCESS_H
#define RAWPROCESS_H
#include "imageprocess.h"
#include "imagestruct.h"

class RawProcess:public ImageOperations{
public:
    RawProcess();
    int transferImage(TransferParamsBuffer& data) override;
    int scaleImage(ScaleParamsBuffer& data)override;
    int rotateImage(RotateParamsBuffer& data)override;
    int denoiseImage(DenoiseParamsBuffer& data)override;
    int sharpenImage(SharpenParamsBuffer& data)override;
};

#endif // GRAYPROCESS_H
