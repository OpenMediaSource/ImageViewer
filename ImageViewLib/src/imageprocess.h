#ifndef IMAGEPROCESS_H
#define IMAGEPROCESS_H

#include <memory>
#include "imageutils.h"

typedef enum {
    IMAGE_FORMAT_NONE=0,
    //normal format
    IMAGE_FORMAT_PNG,
    IMAGE_FORMAT_JPEG,
    IMAGE_FORMAT_BMP,
    // YUV444 series
    IMAGE_FORMAT_YUV,
    IMAGE_FORMAT_AYUV,
    IMAGE_FORMAT_444P,
    IMAGE_FORMAT_YV24,
    IMAGE_FORMAT_YV32,
    IMAGE_FORMAT_Y410,
    IMAGE_FORMAT_Y416,
    // YUV422 series
    IMAGE_FORMAT_YUY2,
    IMAGE_FORMAT_VYUY,
    IMAGE_FORMAT_YVYU,
    IMAGE_FORMAT_P208,
    IMAGE_FORMAT_422H,
    IMAGE_FORMAT_Y210,
    IMAGE_FORMAT_Y216,
    IMAGE_FORMAT_YV16,
    IMAGE_FORMAT_P010,
    IMAGE_FORMAT_P016,
    // YUV420 series
    IMAGE_FORMAT_NV12,
    IMAGE_FORMAT_NV21,
    IMAGE_FORMAT_YV12,
    IMAGE_FORMAT_I420,
    IMAGE_FORMAT_I010,
    // YUV440 series
    IMAGE_FORMAT_422V,
    // YUV411 series
    IMAGE_FORMAT_NV11,
    IMAGE_FORMAT_411P,
    IMAGE_FORMAT_411R,
    // RGB series
    IMAGE_FORMAT_RGBA,
    IMAGE_FORMAT_BGRA,
    IMAGE_FORMAT_ARGB,
    IMAGE_FORMAT_ABGR,
    IMAGE_FORMAT_RGBX,
    IMAGE_FORMAT_BGRX,
    IMAGE_FORMAT_XRGB,
    IMAGE_FORMAT_XBGR,
    IMAGE_FORMAT_RGBP,
    IMAGE_FORMAT_BGRP,
    IMAGE_FORMAT_BGR565,
    IMAGE_FORMAT_RGB565,
    IMAGE_FORMAT_ARGB64,
    IMAGE_FORMAT_ABGR64,
    IMAGE_FORMAT_AR30,
    IMAGE_FORMAT_AB30,
    //gray series
    IMAGE_FORMAT_Y16,
    IMAGE_FORMAT_Y8,
    IMAGE_FORMAT_Y800,
    //other series
    IMAGE_FORMAT_AI44,
    IMAGE_FORMAT_MAX
}ImgFormat;

typedef struct
{
    unsigned char* srcdata;
    unsigned int width;
    unsigned int height;
    ImgFormat srcFormat;
    unsigned char* dstData;
    ImgFormat dstFormat;
}TransferParamsBuffer;

typedef struct
{
    unsigned char* srcData;
    unsigned int srcWidth;
    unsigned int srcHeight;
    unsigned char* dstData;
    unsigned int dstWidth;
    unsigned int dstHeight;
    ImgFormat format;
}ScaleParamsBuffer;

typedef struct
{
    unsigned char* srcData;
    unsigned int width;
    unsigned int height;
    ImgFormat format;
    unsigned char* dstData;
    //[1,4] for [90,270]
    unsigned int rotation;
}RotateParamsBuffer;

typedef struct
{
    unsigned char* srcData;
    unsigned int width;
    unsigned int height;
    ImgFormat format;
    unsigned char* dstData;
    float denoiseFactor;
}DenoiseParamsBuffer;

typedef struct
{
    unsigned char* srcData;
    unsigned int width;
    unsigned int height;
    ImgFormat format;
    unsigned char* dstData;
    float sharpenFactor;
}SharpenParamsBuffer;

class ImageOperations {
public:
    ImageOperations();
    ~ImageOperations();
    virtual void transferImage(TransferParamsBuffer data);
    virtual void scaleImage(ScaleParamsBuffer data);
    virtual void rotateImage(RotateParamsBuffer data);
    virtual void denoiseImage(DenoiseParamsBuffer data);
    virtual void sharpenImage(SharpenParamsBuffer data);
};
class GrayProcess:public ImageOperations
{
public:
    GrayProcess();
    void transferImage(TransferParamsBuffer data) override;
    void scaleImage(ScaleParamsBuffer data)override;
    void rotateImage(RotateParamsBuffer data)override;
    void denoiseImage(DenoiseParamsBuffer data)override;
    void sharpenImage(SharpenParamsBuffer data)override;
private:
    std::shared_ptr<ImageUtils> imageUtils;
};
class YUVProcess:public ImageOperations
{
public:
    YUVProcess();
    void transferImage(TransferParamsBuffer data) override;
    void scaleImage(ScaleParamsBuffer data)override;
    void rotateImage(RotateParamsBuffer data)override;
    void denoiseImage(DenoiseParamsBuffer data)override;
    void sharpenImage(SharpenParamsBuffer data)override;
private:
    std::shared_ptr<ImageUtils> imageUtils;
};
class RGBProcess:public ImageOperations
{
public:
    RGBProcess();
    void transferImage(TransferParamsBuffer data) override;
    void scaleImage(ScaleParamsBuffer data)override;
    void rotateImage(RotateParamsBuffer data)override;
    void denoiseImage(DenoiseParamsBuffer data)override;
    void sharpenImage(SharpenParamsBuffer data)override;
private:
    std::shared_ptr<ImageUtils> imageUtils;
};
#endif // IMAGEPROCESS_H
