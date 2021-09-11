#ifndef GRAYPROCESS_H
#define GRAYPROCESS_H
#include <memory>
#include "imageprocess.h"
#include "imagestruct.h"

class GrayProcess:public ImageOperations{
public:
    GrayProcess();
    void transferImage(TransferParamsBuffer& data) override;
    void scaleImage(ScaleParamsBuffer& data)override;
    void rotateImage(RotateParamsBuffer& data)override;
    void denoiseImage(DenoiseParamsBuffer& data)override;
    void sharpenImage(SharpenParamsBuffer& data)override;
};

#endif // GRAYPROCESS_H
