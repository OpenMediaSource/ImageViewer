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

//for ProcessParamsBuffer some member is
//useful but some members is of no use accoding
//to the relative operation
typedef struct
{
    ImageProcessFlag flag;
    unsigned char* srcData;
    unsigned int srcWidth;
    unsigned int srcHeight;
    ImgFormat srcFormat;
    unsigned char* dstData;
    unsigned int dstWidth;
    unsigned int dstHeight;
    ImgFormat dstFormat;
    unsigned int rotation;
    float denoiseFactor;
    float sharpenFactor;
}ProcessParamsBuffer;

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
