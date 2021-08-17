#ifndef IMAGEHANDER_H
#define IMAGEHANDER_H
#include <memory>
#include <iostream>
#include "imageprocess.h"
#include "rgbprocess.h"
#include "yuvprocess.h"
#include "grayprocess.h"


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
class ProcessParamsBuffer
{
public:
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
};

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
