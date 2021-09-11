#ifndef IMAGEPROCESS_H
#define IMAGEPROCESS_H
#include "imagestruct.h"

class ImageOperations {
public:
    ImageOperations(){};
    virtual void transferImage(TransferParamsBuffer& data){};
    virtual void scaleImage(ScaleParamsBuffer& data){};
    virtual void rotateImage(RotateParamsBuffer& data){};
    virtual void denoiseImage(DenoiseParamsBuffer& data){};
    virtual void sharpenImage(SharpenParamsBuffer& data){};
};

#endif // IMAGEPROCESS_H
