#ifndef IMAGEHANDER_H
#define IMAGEHANDER_H
#include "imageprocess.h"
#include <memory>
#include <iostream>

typedef enum
{
    IMAGE_PROCESS_NONE,
    IMAGE_PROCESS_TRANFER,
    IMAGE_PROCESS_SCALE,
    IMAGE_PROCESS_ROTATE,
    IMAGE_PROCESS_DENOISE,
    IMAGE_PROCESS_SHARPEN,
    IMAGE_PROCESS_MAX
}ImageProcessFlag;

typedef struct
{
    ImageProcessFlag flag;
    TransferParamsBuffer transferBuffer;
    ScaleParamsBuffer scalerBuffer;
    DenoiseParamsBuffer denoiseBuffer;
    SharpenParamsBuffer sharpenBuffer;
}ProcessParamsBuffer;

class ImageHander
{
public:
    ImageHander();
    ~ImageHander();
    void ProcessImage(ProcessParamsBuffer ppBuffer);
private:
    std::shared_ptr<ImageHander> imageHander;
};

#endif // IMAGEHANDER_H
