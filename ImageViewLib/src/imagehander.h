#ifndef IMAGEHANDER_H
#define IMAGEHANDER_H
#include <memory>
#include <iostream>
#include "imagestruct.h"
#include "imageprocess.h"

typedef enum
{
    IMAGE_PROCESS_NONE,
    IMAGE_PROCESS_TRANFER=1,
    IMAGE_PROCESS_SCALE=2,
    IMAGE_PROCESS_ROTATE=4,
    IMAGE_PROCESS_DENOISE=8,
    IMAGE_PROCESS_SHARPEN=16,
    IMAGE_PROCESS_MAX
}ImageProcessType;

//for ProcessParamsBuffer some member is
//useful but some members is of no use accoding
//to the relative operation
class  __ProcessParamsBuffer
{
public:
    ImageProcessType processType;
    TransferParamsBuffer transBuffer;
    ScaleParamsBuffer scaleBuffer;
    RotateParamsBuffer rotateBuffer;
    DenoiseParamsBuffer denoiseBuffer;
    SharpenParamsBuffer sharpenBuffer;
};
using ProcessParamsBuffer = class __ProcessParamsBuffer;

class ImageHander
{
public:
    ImageHander(ImgFormat format);
    ~ImageHander();
    void ProcessImage(ProcessParamsBuffer ppBuffer);
private:
    std::shared_ptr<ImageOperations> imageOps;
};

#endif // IMAGEHANDER_H
