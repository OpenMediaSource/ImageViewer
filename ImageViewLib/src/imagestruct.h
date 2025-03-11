#ifndef IMAGESTRUCT_H
#define IMAGESTRUCT_H

typedef enum {
    IMAGE_FORMAT_NONE=0,
    //normal format
    IMAGE_FORMAT_PNG,
    IMAGE_FORMAT_JPEG,
    IMAGE_FORMAT_BMP,
    IMAGE_FORMAT_GIF,
    IMAGE_FORMAT_PPM,
    IMAGE_FORMAT_PGM,
    IMAGE_FORMAT_PBM,
    IMAGE_FORMAT_XBM,
    IMAGE_FORMAT_XPM,
    IMAGE_FORMAT_ICO,
    IMAGE_FORMAT_NORMAL_MAX,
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
    IMAGE_FORMAT_YUV_MAX,
    // RGB series
    IMAGE_FORMAT_RGB24,
    IMAGE_FORMAT_BGR24,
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
    IMAGE_FORMAT_ARGB4,//A4R4G4B4
    IMAGE_FORMAT_XRGB4,//A4R4G4B4
    IMAGE_FORMAT_A1RGB5,//A1R5G5B5
    IMAGE_FORMAT_X1RGB5,//X1R5G5B5
    IMAGE_FORMAT_RGB_MAX,
    //gray series
    IMAGE_FORMAT_Y16,
    IMAGE_FORMAT_Y8,
    IMAGE_FORMAT_Y800,
    IMAGE_FORMAT_GRAY_MAX,
    //RAW series
    IMAGE_FORMAT_RAW8_RGGB,
    IMAGE_FORMAT_RAW8_GRBG,
    IMAGE_FORMAT_RAW8_BGGR,
    IMAGE_FORMAT_RAW8_GBRG,
    IMAGE_FORMAT_RAW10_RGGB,
    IMAGE_FORMAT_RAW10_GRBG,
    IMAGE_FORMAT_RAW10_BGGR,
    IMAGE_FORMAT_RAW10_GBRG,
    IMAGE_FORMAT_RAW12_RGGB,
    IMAGE_FORMAT_RAW12_GRBG,
    IMAGE_FORMAT_RAW12_BGGR,
    IMAGE_FORMAT_RAW12_GBRG,
    IMAGE_FORMAT_RAW16_RGGB,
    IMAGE_FORMAT_RAW16_GRBG,
    IMAGE_FORMAT_RAW16_BGGR,
    IMAGE_FORMAT_RAW16_GBRG,
    IMAGE_FORMAT_RAW_MAX,
    //other series
    IMAGE_FORMAT_AI44,
    IMAGE_FORMAT_MAX
}ImgFormat;

typedef struct
{
    char name[256];
    ImgFormat format;
    float bytes_per_pix;
}ImageDesc;

typedef struct __PixValue{
    unsigned char x;
    unsigned char y;
    unsigned char z;
    unsigned char a;
}PixValue;

typedef struct __PixPos{
    unsigned int x;
    unsigned int y;
}PixPos;

class __BaseParamsBuffer
{
public:
    unsigned char* srcData;
    unsigned int width;
    unsigned int height;
    ImgFormat srcFormat;
    int opsAlgorithm;
};
using BaseParamsBuffer = class __BaseParamsBuffer;

typedef enum _TransferAlgorithm
{
    TransferAlgorithmDefault=0,
    TransferAlgorithmMax
}TransferAlgorithm;

class __TransferParamsBuffer:public BaseParamsBuffer
{
public:
    unsigned char* dstData;
    ImgFormat dstFormat;
};
using TransferParamsBuffer = class __TransferParamsBuffer;

typedef enum _ScaleAlgorithm
{
    ScaleAlgorithmDefault=0,
    ScaleAlgorithmMax
}ScaleAlgorithm;

class __ScaleParamsBuffer:public BaseParamsBuffer
{
public:
    unsigned char* dstData;
    unsigned int dstWidth;
    unsigned int dstHeight;
};
using ScaleParamsBuffer = class __ScaleParamsBuffer;

typedef enum _RotateAlgorithm
{
    RotateAlgorithmDefault=0,
    RotateAlgorithmMax
}RotateAlgorithm;

class __RotateParamsBuffer:public BaseParamsBuffer
{
public:
    unsigned char* dstData;
    //[1,4] for [90,270]
    unsigned int rotation;
};
using RotateParamsBuffer = class __RotateParamsBuffer;

class __DenoiseParamsBuffer:public BaseParamsBuffer
{
public:
    unsigned char* dstData;
    float denoiseFactor;
};
using DenoiseParamsBuffer = class __DenoiseParamsBuffer;

class __SharpenParamsBuffer:public BaseParamsBuffer
{
public:
    unsigned char* dstData;
    float sharpenFactor;
};
using SharpenParamsBuffer = class __SharpenParamsBuffer;



#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#endif // IMAGESTRUCT_H
