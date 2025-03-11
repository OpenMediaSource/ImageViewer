#include <map>
#include <vector>
#include <math.h>
#include <assert.h>
#include <malloc.h>
#include <string.h>

#include "log.h"
#include "imageutils.h"
#include "imagetiff.h"
#include "imagebmp.h"
#include "imageppm.h"
#include "imagejpg.h"

#define CLIP(x, y) \
    do             \
    {              \
        if (x < y) \
            x = x; \
        else       \
            x = y; \
    } while (0);

std::map<std::string, ImgFormat> formatStringMap = {
    {"PNG", IMAGE_FORMAT_PNG},
    {"JPEG", IMAGE_FORMAT_JPEG},
    {"BMP", IMAGE_FORMAT_BMP},
    {"GIF", IMAGE_FORMAT_GIF},
    {"PPM", IMAGE_FORMAT_PPM},
    {"PGM", IMAGE_FORMAT_PGM},
    {"PBM", IMAGE_FORMAT_PBM},
    {"XBM", IMAGE_FORMAT_XBM},
    {"XPM", IMAGE_FORMAT_XPM},
    {"ICO", IMAGE_FORMAT_ICO},
    // YUV series
    /*
    YUV,AYUV,444P,YV24,YV32,Y410,Y416,YUY2
    VYUY,YVYU,P208,422H,Y210,Y216,YV16,P010
    P016,NV12,NV21,YV12,I420,I010,422V,NV11
    411P,411R
    */
    {"YUV", IMAGE_FORMAT_YUV},
    {"AYUV", IMAGE_FORMAT_AYUV},
    {"444P", IMAGE_FORMAT_444P},
    {"YV24", IMAGE_FORMAT_YV24},
    {"YV32", IMAGE_FORMAT_YV32},
    {"Y410", IMAGE_FORMAT_Y410},
    {"Y416", IMAGE_FORMAT_Y416},
    {"YUY2", IMAGE_FORMAT_YUY2},
    {"VYUY", IMAGE_FORMAT_VYUY},
    {"YVYU", IMAGE_FORMAT_YVYU},
    {"P208", IMAGE_FORMAT_P208},
    {"422H", IMAGE_FORMAT_422H},
    {"Y210", IMAGE_FORMAT_Y210},
    {"Y216", IMAGE_FORMAT_Y216},
    {"YV16", IMAGE_FORMAT_YV16},
    {"P010", IMAGE_FORMAT_P010},
    {"P016", IMAGE_FORMAT_P016},
    {"NV12", IMAGE_FORMAT_NV12},
    {"NV21", IMAGE_FORMAT_NV21},
    {"YV12", IMAGE_FORMAT_YV12},
    {"I420", IMAGE_FORMAT_I420},
    {"I010", IMAGE_FORMAT_I010},
    {"422V", IMAGE_FORMAT_422V},
    {"NV11", IMAGE_FORMAT_NV11},
    {"411P", IMAGE_FORMAT_411P},
    {"411R", IMAGE_FORMAT_411R},

    // RGB series
    /*
    RGB24,RGBA,BGRA,ARGB,ABGR,RGBX,BGRX
    XRGB,XBGR,RGBP,BGRP,BGR565,RGB565
    ARGB64,ABGR64,AR30,AB30,A1RGB5,X1RGB5
    ARGB4,XRGB4
    */
    {"RGB24", IMAGE_FORMAT_RGB24},
    {"BGR24", IMAGE_FORMAT_BGR24},
    {"RGBA", IMAGE_FORMAT_RGBA},
    {"BGRA", IMAGE_FORMAT_BGRA},
    {"ARGB", IMAGE_FORMAT_ARGB},
    {"ABGR", IMAGE_FORMAT_ABGR},
    {"RGBX", IMAGE_FORMAT_RGBX},
    {"BGRX", IMAGE_FORMAT_BGRX},
    {"XRGB", IMAGE_FORMAT_XRGB},
    {"XBGR", IMAGE_FORMAT_XBGR},
    {"RGBP", IMAGE_FORMAT_RGBP},
    {"BGRP", IMAGE_FORMAT_BGRP},
    {"BGR565", IMAGE_FORMAT_BGR565},
    {"RGB565", IMAGE_FORMAT_RGB565},
    {"ARGB64", IMAGE_FORMAT_ARGB64}, // A16B16G16R16
    {"ABGR64", IMAGE_FORMAT_ABGR64}, // X16B16G16R16
    {"AR30", IMAGE_FORMAT_AR30},     // A2R10G10B10
    {"AB30", IMAGE_FORMAT_AB30},     // A2B10G10R10
    {"A1RGB5", IMAGE_FORMAT_A1RGB5}, // A1B5G5R5
    {"X1RGB5", IMAGE_FORMAT_X1RGB5}, // X1B5G5R5
    {"ARGB4", IMAGE_FORMAT_ARGB4},   // A1B5G5R5
    {"XRGB4", IMAGE_FORMAT_XRGB4},   // X1B5G5R5
    // gray series
    /*
    Y16,Y8
    */
    {"Y16", IMAGE_FORMAT_Y16},
    {"Y8", IMAGE_FORMAT_Y8},
    {"Y800", IMAGE_FORMAT_Y800},
    // RAW series
    /*
    Y16,Y8
    */
    {"RAW8_RGGB", IMAGE_FORMAT_RAW8_RGGB},
    {"RAW8_GRBG", IMAGE_FORMAT_RAW8_GRBG},
    {"RAW8_BGGR", IMAGE_FORMAT_RAW8_BGGR},
    {"RAW8_GBRG", IMAGE_FORMAT_RAW8_GBRG},
    {"RAW10_RGGB", IMAGE_FORMAT_RAW10_RGGB},
    {"RAW10_GRBG", IMAGE_FORMAT_RAW10_GRBG},
    {"RAW10_BGGR", IMAGE_FORMAT_RAW10_BGGR},
    {"RAW10_GBRG", IMAGE_FORMAT_RAW10_GBRG},
    {"RAW12_RGGB", IMAGE_FORMAT_RAW12_RGGB},
    {"RAW12_GRBG", IMAGE_FORMAT_RAW12_GRBG},
    {"RAW12_BGGR", IMAGE_FORMAT_RAW12_BGGR},
    {"RAW12_GBRG", IMAGE_FORMAT_RAW12_GBRG},
    {"RAW16_RGGB", IMAGE_FORMAT_RAW16_RGGB},
    {"RAW16_GRBG", IMAGE_FORMAT_RAW16_GRBG},
    {"RAW16_BGGR", IMAGE_FORMAT_RAW16_BGGR},
    {"RAW16_GBRG", IMAGE_FORMAT_RAW16_GBRG}};
// static ImageDesc formatDesc[]={
//     {"PNG",IMAGE_FORMAT_PNG,0},
//     {"JPEG",IMAGE_FORMAT_JPEG,0},
//     {"BMP",IMAGE_FORMAT_BMP,0},

//     //YUV series
//     {"YUV",IMAGE_FORMAT_YUV,3},
//     {"AYUV",IMAGE_FORMAT_AYUV,4},
//     {"444P",IMAGE_FORMAT_444P,3},
//     {"YV24",IMAGE_FORMAT_YV24,3},
//     {"YV32",IMAGE_FORMAT_YV32,4},
//     {"Y410",IMAGE_FORMAT_Y410,4},
//     {"Y416",IMAGE_FORMAT_Y416,8},
//     {"YUY2",IMAGE_FORMAT_YUY2,2},
//     {"YUYV",IMAGE_FORMAT_YUY2,2},
//     {"VYUY",IMAGE_FORMAT_VYUY,2},
//     {"YVYU",IMAGE_FORMAT_YVYU,2},
//     {"P208",IMAGE_FORMAT_P208,2},
//     {"422H",IMAGE_FORMAT_422H,2},
//     {"Y210",IMAGE_FORMAT_Y210,4},
//     {"Y216",IMAGE_FORMAT_Y216,4},
//     {"YV16",IMAGE_FORMAT_YV16,4},
//     {"P010",IMAGE_FORMAT_P010,3},
//     {"P016",IMAGE_FORMAT_P016,3},
//     {"NV12",IMAGE_FORMAT_NV12,1.5},
//     {"NV21",IMAGE_FORMAT_NV21,1.5},
//     {"YV12(IMC3)",IMAGE_FORMAT_YV12,1.5},
//     {"I420(IYUV)",IMAGE_FORMAT_I420,1.5},
//     {"I010",IMAGE_FORMAT_I010,3},
//     {"422V",IMAGE_FORMAT_422V,2},
//     {"NV11",IMAGE_FORMAT_NV11,1.5},
//     {"411P",IMAGE_FORMAT_411P,1.5},
//     {"411R",IMAGE_FORMAT_411R,1.5},

//     // RGB series
//     {"RGB24",IMAGE_FORMAT_RGB24,3},
//     {"RGBA",IMAGE_FORMAT_RGBA,4},
//     {"BGRA",IMAGE_FORMAT_BGRA,4},
//     {"ARGB",IMAGE_FORMAT_ARGB,4},
//     {"ABGR",IMAGE_FORMAT_ABGR,4},
//     {"RGBX",IMAGE_FORMAT_RGBX,4},
//     {"BGRX",IMAGE_FORMAT_BGRX,4},
//     {"XRGB",IMAGE_FORMAT_XRGB,4},
//     {"XBGR",IMAGE_FORMAT_XBGR,4},
//     {"RGBP",IMAGE_FORMAT_RGBP,3},
//     {"BGRP",IMAGE_FORMAT_BGRP,3},
//     {"BGR565",IMAGE_FORMAT_BGR565,2},
//     {"RGB565",IMAGE_FORMAT_RGB565,2},
//     {"ARGB64",IMAGE_FORMAT_ARGB64,8},
//     {"ABGR64",IMAGE_FORMAT_ABGR64,8},
//     {"AR30",IMAGE_FORMAT_AR30,4},
//     {"AB30",IMAGE_FORMAT_AB30,4},
//     {"A1RGB5",IMAGE_FORMAT_A1RGB5},//A1B5G5R5
//     {"X1RGB5",IMAGE_FORMAT_X1RGB5},//X1B5G5R5
//     //gray series
//     {"Y16",IMAGE_FORMAT_Y16,2},
//     {"Y8",IMAGE_FORMAT_Y8,1},
//     {"Y800",IMAGE_FORMAT_Y800,1}
// };
std::vector<ImgFormat> querySupportFormats()
{
    std::vector<ImgFormat> suppotedFmts;
    suppotedFmts.clear();
    std::map<std::string, ImgFormat>::iterator it;
    for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
    {
        suppotedFmts.push_back(it->second);
    }
    return suppotedFmts;
}
bool isNormalFormat(ImgFormat format)
{
    return (format >= IMAGE_FORMAT_NONE) && (format <= IMAGE_FORMAT_NORMAL_MAX);
}
bool isYUVFormat(ImgFormat format)
{
    return (format > IMAGE_FORMAT_NORMAL_MAX) && (format < IMAGE_FORMAT_YUV_MAX);
}
bool isRGBFormat(ImgFormat format)
{
    return (format > IMAGE_FORMAT_YUV_MAX) && (format < IMAGE_FORMAT_RGB_MAX);
}
bool isGRAYFormat(ImgFormat format)
{
    return (format > IMAGE_FORMAT_RGB_MAX) && (format < IMAGE_FORMAT_GRAY_MAX);
}
bool isRAWFormat(ImgFormat format)
{
    return (format > IMAGE_FORMAT_GRAY_MAX) && (format < IMAGE_FORMAT_RAW_MAX);
}
int mapStringToFormat(string value)
{
    std::map<std::string, ImgFormat>::iterator it;
    for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
    {
        if (!strcasecmp(it->first.c_str(), value.c_str()))
        {
            return it->second;
        }
    }
    return -1;
}
string mapFormatToString(int value)
{
    std::map<std::string, ImgFormat>::iterator it;
    for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
    {
        if (it->second == (ImgFormat)value)
        {
            return it->first;
        }
    }
    return "";
}
// #define TOSTR(enumCase) case enumCase: return #enumCase

// const char *processTypeStr(ImageProcessType type)
// {
//     switch (type) {
//     TOSTR(VAProfileNone);
//     default: break;
//     }
//     return "<unknown profile>";
// }
unsigned int getImageBitsPerPix(int format)
{
    unsigned int bitsPerPix = 0;
    switch (format)
    {
        // YUV444 series
    case IMAGE_FORMAT_YUV:
    case IMAGE_FORMAT_444P:
    case IMAGE_FORMAT_YV24:
        bitsPerPix = 24;
        break;
    case IMAGE_FORMAT_AYUV:
    case IMAGE_FORMAT_YV32:
    case IMAGE_FORMAT_Y410:
        bitsPerPix = 32;
        break;
    case IMAGE_FORMAT_Y416:
        bitsPerPix = 64;
        break;
    case IMAGE_FORMAT_YUY2:
    case IMAGE_FORMAT_VYUY:
    case IMAGE_FORMAT_YVYU:
    case IMAGE_FORMAT_P208:
    case IMAGE_FORMAT_422H:
    case IMAGE_FORMAT_Y210:
    case IMAGE_FORMAT_YV16:
        bitsPerPix = 16;
        break;
    case IMAGE_FORMAT_Y216:
        bitsPerPix = 64;
        break;
    case IMAGE_FORMAT_P010:
    case IMAGE_FORMAT_P016:
        bitsPerPix = 24;
        break;
    case IMAGE_FORMAT_NV12:
    case IMAGE_FORMAT_NV21:
    case IMAGE_FORMAT_YV12:
    case IMAGE_FORMAT_I420:
        bitsPerPix = 12;
        break;
    case IMAGE_FORMAT_I010:
        bitsPerPix = 24;
        break;
    case IMAGE_FORMAT_422V:
        bitsPerPix = 16;
        break;
    case IMAGE_FORMAT_NV11:
    case IMAGE_FORMAT_411P:
    case IMAGE_FORMAT_411R:
        bitsPerPix = 12;
        break;
    case IMAGE_FORMAT_RGBA:
    case IMAGE_FORMAT_BGRA:
    case IMAGE_FORMAT_ARGB:
    case IMAGE_FORMAT_ABGR:
    case IMAGE_FORMAT_RGBX:
    case IMAGE_FORMAT_BGRX:
    case IMAGE_FORMAT_XRGB:
    case IMAGE_FORMAT_XBGR:
    case IMAGE_FORMAT_AR30:
    case IMAGE_FORMAT_AB30:
        bitsPerPix = 32;
        break;
    case IMAGE_FORMAT_RGBP:
    case IMAGE_FORMAT_BGRP:
    case IMAGE_FORMAT_RGB24:
    case IMAGE_FORMAT_BGR24:
        bitsPerPix = 24;
        break;
    case IMAGE_FORMAT_BGR565:
    case IMAGE_FORMAT_RGB565:
    case IMAGE_FORMAT_ARGB4:
    case IMAGE_FORMAT_XRGB4:
    case IMAGE_FORMAT_X1RGB5:
    case IMAGE_FORMAT_A1RGB5:
        bitsPerPix = 16;
        break;
    case IMAGE_FORMAT_ARGB64:
    case IMAGE_FORMAT_ABGR64:
        bitsPerPix = 64;
        break;
    case IMAGE_FORMAT_Y8:
    case IMAGE_FORMAT_Y800:
        bitsPerPix = 8;
        break;
    case IMAGE_FORMAT_Y16:
        bitsPerPix = 16;
        break;
    case IMAGE_FORMAT_AI44:
        bitsPerPix = 8;
        break;
    case IMAGE_FORMAT_RAW8_RGGB:
    case IMAGE_FORMAT_RAW8_GBRG:
    case IMAGE_FORMAT_RAW8_BGGR:
    case IMAGE_FORMAT_RAW8_GRBG:
        bitsPerPix = 8;
        break;
    case IMAGE_FORMAT_RAW10_RGGB:
    case IMAGE_FORMAT_RAW10_GBRG:
    case IMAGE_FORMAT_RAW10_BGGR:
    case IMAGE_FORMAT_RAW10_GRBG:
    case IMAGE_FORMAT_RAW12_RGGB:
    case IMAGE_FORMAT_RAW12_GBRG:
    case IMAGE_FORMAT_RAW12_BGGR:
    case IMAGE_FORMAT_RAW12_GRBG:
    case IMAGE_FORMAT_RAW16_RGGB:
    case IMAGE_FORMAT_RAW16_GBRG:
    case IMAGE_FORMAT_RAW16_BGGR:
    case IMAGE_FORMAT_RAW16_GRBG:
        bitsPerPix = 16;
        break;
    default:
        LOGI("unkown format");
        break;
    }
    return bitsPerPix;
}
unsigned int caculateImageSize(unsigned int width, unsigned int height, int format)
{
    unsigned int size = 0;
    unsigned int bitsPerPix = getImageBitsPerPix(format);
    size = width * height * bitsPerPix;
    if (size % 8)
    {
        LOGI(" unsupport image size");
        return -1;
    }
    return size / 8;
}
int readFileToMem(const char *filename, int size, unsigned char *image)
{
    if (image == nullptr)
    {
        LOGI("image ptr is null");
        return -1;
    }

    if (access(filename, F_OK))
    {
        LOGE("file %s not exsist", filename);
        return -1;
    }
    FILE *fd = fopen(filename, "rb");
    if (fd == NULL)
    {
        LOGE("open failed!");
        exit(1);
    }
    size_t read_size = fread(image, size, 1, fd);
    if (read_size < 0)
    {
        LOGI("read file %s failed", filename);
        return -2;
    }
    fclose(fd);
    return 0;
}
int writeMemToFile(const char *filename, int size, unsigned char *image)
{
    if (image == nullptr)
    {
        LOGE("image ptr is null");
        return -1;
    }
    FILE *fd = fopen(filename, "wb");
    if (fd == NULL)
    {
        LOGE("open file %s failed!", filename);
        exit(1);
    }
    size_t write_size = fwrite(image, size, 1, fd);
    if (write_size < 0)
    {
        LOGE("write file %s failed", filename);
        return -2;
    }
    fclose(fd);
    return 0;
}
unsigned long getCurrentTime()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000000 + tv.tv_usec;
}

int setYUVValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int yuv_format)
{
    if (isYUVFormat((ImgFormat)yuv_format) == false)
    {
        LOGE("only support YUV formats to set");
        return -1;
    }
    if (yuv_format == IMAGE_FORMAT_YUV)
    {
        int pix_stride = 3;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride) = p_value.x;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = p_value.y;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2) = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_AYUV)
    {
        int pix_stride = 4;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride) = p_value.a;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = p_value.x;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2) = p_value.y;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3) = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_YUY2)
    {
        int pix_stride = 2;
        if (p_pos.x % 2)
        {
            *(src + (p_pos.y * width + p_pos.x) * pix_stride) = p_value.x;
            *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = p_value.y;
        }
        else
        {
            *(src + (p_pos.y * width + p_pos.x) * pix_stride) = p_value.x;
            *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = p_value.z;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_444P)
    {
        *(src + p_pos.y * width + p_pos.x) = p_value.x;
        *(src + width * height + p_pos.y * width + p_pos.x) = p_value.y;
        *(src + width * height * 2 + p_pos.y * width + p_pos.x) = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_YV24)
    {
        *(src + p_pos.y * width + p_pos.x) = p_value.x;
        *(src + width * height + p_pos.y * width + p_pos.x) = p_value.z;
        *(src + width * height * 2 + p_pos.y * width + p_pos.x) = p_value.y;
    }
    else if (yuv_format == IMAGE_FORMAT_YV32)
    {
        *(src + p_pos.y * width + p_pos.x) = p_value.x;
        *(src + width * height + p_pos.y * width + p_pos.x) = p_value.z;
        *(src + width * height * 2 + p_pos.y * width + p_pos.x) = p_value.y;
        *(src + width * height * 3 + p_pos.y * width + p_pos.x) = p_value.a;
    }
    else if (yuv_format == IMAGE_FORMAT_Y410)
    {
        int pix_stride = 4;
        float factor = (pow(2, 8) - 1) / (pow(2, 10) - 1);
        float factor_a = (pow(2, 8) - 1) / (pow(2, 2) - 1);
        unsigned short sa = p_value.a / factor_a;
        unsigned short sz = p_value.z / factor;
        unsigned short sx = p_value.x / factor;
        unsigned short sy = p_value.y / factor;

        unsigned char a = (sa << 6) + ((sz & 0x3f0) >> 4);
        unsigned char z = ((sz & 0x0f) << 4) + ((sx & 0x3c) >> 6);
        unsigned char x = ((sx & 0x3f) << 2) + ((sy & 0x300) >> 8);
        unsigned char y = sy & 0xff;

        *(src + (p_pos.y * width + p_pos.x) * pix_stride) = a;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = z;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2) = x;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3) = y;
    }
    else if (yuv_format == IMAGE_FORMAT_Y416)
    {
        int pix_stride = 8;
        float factor = (pow(2, 8) - 1) / (pow(2, 16) - 1);
        unsigned short a = p_value.a / factor;
        unsigned short z = p_value.z / factor;
        unsigned short x = p_value.x / factor;
        unsigned short y = p_value.y / factor;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride) = a & 0xff00;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = a & 0xff;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2) = z & 0xff00;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3) = z & 0xff;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 4) = x & 0xff00;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 5) = x & 0xff;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 6) = y & 0xff00;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 7) = y & 0xff;
    }

    else if (yuv_format == IMAGE_FORMAT_YUY2)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char *y0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *u0 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *y1 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *v1 = (src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.y % 2 == 0)
        {
            *y0 = p_value.x;
            *u0 = p_value.y;
        }
        else
        {
            *y1 = p_value.x;
            *v1 = p_value.z;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_VYUY)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char *v0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *y0 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *u1 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *y1 = (src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            *y0 = p_value.x;
            *v0 = p_value.z;
        }
        else
        {
            *y1 = p_value.x;
            *u1 = p_value.y;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_YVYU)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char *y0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *v0 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *y1 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *u1 = (src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            *y0 = p_value.x;
            *v0 = p_value.z;
        }
        else
        {
            *y1 = p_value.x;
            *u1 = p_value.y;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_P208)
    {
        int pix_stride = 2;
        int index = p_pos.x / 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.y);
        unsigned char *u = (src + width * height + p_pos.y * width + index * pix_stride);
        unsigned char *v = (src + width * height + p_pos.y * width + index * pix_stride + 1);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_422H)
    {
        int index = p_pos.x / 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + width * height + p_pos.y * width / 2 + index);
        unsigned char *v = (src + width * height + width * height / 2 + p_pos.y * width / 2 + index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_Y210)
    {
        int pix_stride = 2;
        int index = p_pos.x / 2;
        unsigned char *tfx0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *tfx1 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *tfy0 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *tfy1 = (src + (p_pos.y * width + index) * pix_stride + 3);

        float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
        y *= factor;
        u *= factor;
        v *= factor;
        if (p_pos.x % 2)
        {
            *tfx0 = y & 0xff00;
            *tfx1 = y & 0xc0;
            *tfy0 = u & 0xff00;
            *tfy1 = u & 0xc0;
        }
        else
        {
            *tfx0 = y & 0xff00;
            *tfx1 = y & 0xc0;
            *tfy0 = v & 0xff00;
            *tfy1 = v & 0xc0;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_Y216)
    {
        int pix_stride = 2;
        int index = p_pos.x / 2;
        unsigned char *tfx0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *tfx1 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *tfy0 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *tfy1 = (src + (p_pos.y * width + index) * pix_stride + 3);

        float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
        y *= factor;
        u *= factor;
        v *= factor;
        if (p_pos.x % 2)
        {
            *tfx0 = y & 0xff00;
            *tfx1 = y & 0xff;
            *tfy0 = u & 0xff00;
            *tfy1 = u & 0xff;
        }
        else
        {
            *tfx0 = y & 0xff00;
            *tfx1 = y & 0xff;
            *tfy0 = v & 0xff00;
            *tfy1 = v & 0xff;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_422H)
    {
        int index = p_pos.x / 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + width * height + p_pos.x * width + index);
        unsigned char *v = (src + width * height + width * height / 2 + p_pos.y * width + index);
        if (p_pos.x % 2)
        {
            *y = p_value.x;
            *u = p_value.y;
        }
        else
        {
            *y = p_value.x;
            *v = p_value.z;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_P010)
    {

        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned short *y_p = ((unsigned short *)src + p_pos.y * width + p_pos.x);
        unsigned short *u_p = ((unsigned short *)src + nv_step + nv_index);
        unsigned short *v_p = ((unsigned short *)src + nv_step + nv_index + 1);

        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
        *y_p = (y << 8) | ((y & 0xc0) >> 6);
        *u_p = (u << 8) | ((u & 0xc0) >> 6);
        *v_p = (v << 8) | ((v & 0xc0) >> 6);
    }
    else if (yuv_format == IMAGE_FORMAT_P016)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned short *y_p = ((unsigned short *)src + p_pos.y * width + p_pos.x);
        unsigned short *u_p = ((unsigned short *)src + nv_step + nv_index);
        unsigned short *v_p = ((unsigned short *)src + nv_step + nv_index + 1);
        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
        *y_p = (y << 8) | ((y & 0xc0) >> 6);
        *u_p = (u << 8) | ((u & 0xc0) >> 6);
        *v_p = (v << 8) | ((v & 0xc0) >> 6);
    }
    else if (yuv_format == IMAGE_FORMAT_NV12)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + nv_step + nv_index);
        unsigned char *v = (src + nv_step + nv_index + 1);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_NV21)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *v = (src + nv_step + nv_index);
        unsigned char *u = (src + nv_step + nv_index + 1);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_YV12)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + width * height + nv_index);
        unsigned char *v = (src + width * height + width * height / 4 + nv_index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_I420)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *v = (src + width * height + nv_index);
        unsigned char *u = (src + width * height + width * height / 4 + nv_index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_I010)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        unsigned char *y0 = (src + p_pos.y * width + p_pos.x);
        unsigned char *y1 = (src + p_pos.y * width + p_pos.x + 1);
        unsigned char *u0 = (src + width * height + nv_index);
        unsigned char *u1 = (src + width * height + nv_index + 1);
        unsigned char *v0 = (src + width * height + width * height / 4 + nv_index);
        unsigned char *v1 = (src + width * height + width * height / 4 + nv_index + 1);

        float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
        y *= factor;
        u *= factor;
        v *= factor;
        *y0 = y & 0xff00;
        *y1 = y & 0xc0;
        *u0 = u & 0xff00;
        *u1 = u & 0xc0;
        *v0 = v & 0xff00;
        *v1 = v & 0xc0;
    }
    else if (yuv_format == IMAGE_FORMAT_422V)
    {
        int index = p_pos.y / 4;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + width * height + index * width + index);
        unsigned char *v = (src + width * height + width * height / 2 + index * width + index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_NV11)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width / 2 + (p_pos.x / 4) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + nv_step + nv_index);
        unsigned char *v = (src + nv_step + nv_index + 1);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_411P)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width / 4 + (p_pos.x / 4);
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + nv_step + nv_index);
        unsigned char *v = (src + nv_step + nv_step / 4 + nv_index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else
    {
        LOGE("not supported yuv format %d,%s", yuv_format, mapFormatToString(yuv_format).c_str());
        return -1;
    }
    return 0;
}
int getRGBValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int rgb_format)
{
    if (isRGBFormat((ImgFormat)rgb_format) == false)
    {
        LOGE("only support RGB formats to get");
        return -1;
    }
    if (rgb_format == IMAGE_FORMAT_RGBA || rgb_format == IMAGE_FORMAT_RGBX)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr);
        p_value.y = *(pix_ptr + 1);
        p_value.z = *(pix_ptr + 2);
        p_value.a = *(pix_ptr + 3);
    }
    else if (rgb_format == IMAGE_FORMAT_RGB24)
    {
        int pix_stride = 3;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr);
        p_value.y = *(pix_ptr + 1);
        p_value.z = *(pix_ptr + 2);
        p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_BGR24)
    {
        int pix_stride = 3;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr + 2);
        p_value.y = *(pix_ptr + 1);
        p_value.z = *(pix_ptr);
        p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_BGRA || rgb_format == IMAGE_FORMAT_BGRX)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr + 2);
        p_value.y = *(pix_ptr + 1);
        p_value.z = *(pix_ptr);
        p_value.a = *(pix_ptr + 3);
    }
    else if (rgb_format == IMAGE_FORMAT_ABGR || rgb_format == IMAGE_FORMAT_XBGR)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr + 3);
        p_value.y = *(pix_ptr + 2);
        p_value.z = *(pix_ptr + 1);
        p_value.a = *(pix_ptr);
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB || rgb_format == IMAGE_FORMAT_XRGB)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr + 1);
        p_value.y = *(pix_ptr + 2);
        p_value.z = *(pix_ptr + 3);
        p_value.a = *(pix_ptr);
    }
    else if (rgb_format == IMAGE_FORMAT_RGBP)
    {
        unsigned char *pix_ptr_r = src + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_g = pix_ptr_r + width * height + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_b = pix_ptr_g + width * height * 2 + p_pos.y * width + p_pos.x;
        p_value.x = *pix_ptr_r;
        p_value.y = *pix_ptr_g;
        p_value.z = *pix_ptr_b;
    }
    else if (rgb_format == IMAGE_FORMAT_BGRP)
    {
        unsigned char *pix_ptr_b = src + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_g = pix_ptr_b + width * height + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_r = pix_ptr_g + width * height * 2 + p_pos.y * width + p_pos.x;
        p_value.x = *pix_ptr_r;
        p_value.y = *pix_ptr_g;
        p_value.z = *pix_ptr_b;
    }
    else if (rgb_format == IMAGE_FORMAT_AR30)
    {
        float factor_xyz = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        float factor_a = (pow(2, 2) - 1) / (pow(2, 8) - 1);
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char sa = *pix_ptr;
        unsigned char sr = *(pix_ptr + 1);
        unsigned char sg = *(pix_ptr + 2);
        unsigned char sb = *(pix_ptr + 3);
        unsigned short a = sa, r = sr, g = sg, b = sb;
        unsigned short ta = (a & 0xc0) >> 6;
        unsigned short tr = ((a & 0x3f) << 4) + ((r & 0xf0) >> 4);
        unsigned short tg = ((r & 0x0f) << 6) + ((g & 0xfc) >> 2);
        unsigned short tb = ((g & 0x03) << 8) + b;
        p_value.x = tr / factor_xyz;
        p_value.y = tg / factor_xyz;
        p_value.z = tb / factor_xyz;
        p_value.a = ta / factor_a;
    }
    else if (rgb_format == IMAGE_FORMAT_AB30)
    {
        float factor_xyz = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        float factor_a = (pow(2, 2) - 1) / (pow(2, 8) - 1);
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char sa = *pix_ptr;
        unsigned char sb = *(pix_ptr + 1);
        unsigned char sg = *(pix_ptr + 2);
        unsigned char sr = *(pix_ptr + 3);
        unsigned short a = sa, r = sr, g = sg, b = sb;
        unsigned short ta = (a & 0xc0) >> 6;
        unsigned short tb = ((a & 0x3f) << 4) + ((b & 0xf0) >> 4);
        unsigned short tg = ((b & 0x0f) << 6) + ((g & 0xfc) >> 2);
        unsigned short tr = ((g & 0x03) << 8) + r;
        p_value.x = tr / factor_xyz;
        p_value.y = tg / factor_xyz;
        p_value.z = tb / factor_xyz;
        p_value.a = ta / factor_a;
    }
    else if (rgb_format == IMAGE_FORMAT_RGB565)
    {
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char pix_ptr_f = *pix_ptr;
        unsigned char pix_ptr_s = *(pix_ptr + 1);
        unsigned short f = pix_ptr_f, s = pix_ptr_s;
        // rgb565 store in mem in little endian order
        unsigned short tr = ((s & 0xf8) >> 3);
        unsigned short tg = ((s & 0x07) << 3) + ((f & 0xe0) >> 5);
        unsigned short tb = f & 0x1f;
        // rgb565 to rgb24 need compensate low bits
        p_value.x = tr << 3 | (tr >> 2);
        p_value.y = tg << 2 | (tg >> 4);
        p_value.z = tb << 3 | (tb >> 2);
        p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_BGR565)
    {
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char pix_ptr_f = *pix_ptr;
        unsigned char pix_ptr_s = *(pix_ptr + 1);
        unsigned short f = pix_ptr_f, s = pix_ptr_s;
        // rgb565 store in mem in little endian order
        unsigned short tb = ((s & 0xf8) >> 3);
        unsigned short tg = ((s & 0x07) << 3) + ((s & 0xe0) >> 5);
        unsigned short tr = f & 0x1f;
        // bgr565 to rgb24 need compensate low bits
        p_value.x = tr << 3 | (tr >> 2);
        p_value.y = tg << 2 | (tg >> 4);
        p_value.z = tb << 3 | (tb >> 2);
        p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_A1RGB5 || rgb_format == IMAGE_FORMAT_X1RGB5)
    {
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char pix_ptr_f = *pix_ptr;
        unsigned char pix_ptr_s = *(pix_ptr + 1);
        unsigned short f = pix_ptr_f, s = pix_ptr_s;
        // rgb565 store in mem in little endian order
        unsigned short ta = (f & 0x01);
        unsigned short tr = ((f & 0x3e) >> 1);
        unsigned short tg = ((f & 0xc0) >> 6) + ((s & 0x07) << 2);
        unsigned short tb = f & 0x1f;
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = tr << 3 | (tr >> 2);
        p_value.y = tg << 3 | (tg >> 2);
        p_value.z = tb << 3 | (tb >> 2);
        if (rgb_format == IMAGE_FORMAT_A1RGB5)
            p_value.a = ta == 0 ? 0 : 0xff;
        else
            p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB4 || rgb_format == IMAGE_FORMAT_XRGB4)
    {
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char pix_ptr_f = *pix_ptr;
        unsigned char pix_ptr_s = *(pix_ptr + 1);
        unsigned short f = pix_ptr_f, s = pix_ptr_s;
        // rgb565 store in mem in little endian order
        unsigned short ta = (f & 0x0f);
        unsigned short tr = ((f & 0xf0) >> 4);
        unsigned short tg = ((s & 0x0f));
        unsigned short tb = ((s & 0xf0) >> 4);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr << 4) | (tr);
        p_value.y = (tg << 4) | (tg);
        p_value.z = (tb << 4) | (tb);
        if (rgb_format == IMAGE_FORMAT_ARGB4)
            p_value.a = ((ta << 4) | ta);
        else
            p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB64)
    {
        int pix_stride = 8;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        // rgb565 store in mem in little endian order
        unsigned short ta = *pix_ptr;
        unsigned short tr = *(pix_ptr + 2);
        unsigned short tg = *(pix_ptr + 4);
        unsigned short tb = *(pix_ptr + 6);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr >> 8);
        p_value.y = (tg >> 8);
        p_value.z = (tb >> 8);
        p_value.a = ta >> 8;
    }
    else if (rgb_format == IMAGE_FORMAT_ABGR64)
    {
        int pix_stride = 8;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        // rgb565 store in mem in little endian order
        unsigned short ta = *pix_ptr;
        unsigned short tb = *(pix_ptr + 2);
        unsigned short tg = *(pix_ptr + 4);
        unsigned short tr = *(pix_ptr + 6);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr >> 8);
        p_value.y = (tg >> 8);
        p_value.z = (tb >> 8);
        p_value.a = ta >> 8;
    }
    else
    {
        LOGE("not supported rgb format %d,%s", rgb_format, mapFormatToString(rgb_format).c_str());
        return -1;
    }
    return 0;
}
static void ClearBorders(uint8_t *rgb, int sx, int sy, int w)
{
    int i, j;
    // black edges are added with a width w:
    i = 3 * sx * w - 1;
    j = 3 * sx * sy - 1;
    while (i >= 0)
    {
        rgb[i--] = 0;
        rgb[j--] = 0;
    }
    int low = sx * (w - 1) * 3 - 1 + w * 3;
    i = low + sx * (sy - w * 2 + 1) * 3;
    while (i > low)
    {
        j = 6 * w;
        while (j > 0)
        {
            rgb[i--] = 0;
            j--;
        }
        i -= (sx - 2 * w) * 3;
    }
}

int bayerBilinear(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile)
{
    assert(isRAWFormat(tile));
    const int bayerStep = sx;
    const int rgbStep = 3 * sx;
    int width = sx;
    int height = sy;
    /*
       the two letters  of the OpenCV name are respectively
       the 4th and 3rd letters from the blinky name,
       and we also have to switch R and B (OpenCV is BGR)

       CV_BayerBG2BGR <-> IMAGE_FORMAT_BGGR
       CV_BayerGB2BGR <-> IMAGE_FORMAT_GBRG
       CV_BayerGR2BGR <-> IMAGE_FORMAT_GRBG

       int blue = tile == CV_BayerBG2BGR || tile == CV_BayerGB2BGR ? -1 : 1;
       int start_with_green = tile == CV_BayerGB2BGR || tile == CV_BayerGR2BGR;
     */
    int blue = tile == IMAGE_FORMAT_RAW8_BGGR || tile == IMAGE_FORMAT_RAW8_GBRG ? -1 : 1;
    int start_with_green = tile == IMAGE_FORMAT_RAW8_GBRG || tile == IMAGE_FORMAT_RAW8_GRBG;

    ClearBorders(rgb, sx, sy, 1);
    rgb += rgbStep + 3 + 1;
    height -= 2;
    width -= 2;

    for (; height--; bayer += bayerStep, rgb += rgbStep)
    {
        int t0, t1;
        const uint8_t *bayerEnd = bayer + width;

        if (start_with_green)
        {
            /* OpenCV has a bug in the next line, which was
               t0 = (bayer[0] + bayer[bayerStep * 2] + 1) >> 1; */
            t0 = (bayer[1] + bayer[bayerStep * 2 + 1] + 1) >> 1;
            t1 = (bayer[bayerStep] + bayer[bayerStep + 2] + 1) >> 1;
            rgb[-blue] = (uint8_t)t0;
            rgb[0] = bayer[bayerStep + 1];
            rgb[blue] = (uint8_t)t1;
            bayer++;
            rgb += 3;
        }

        if (blue > 0)
        {
            for (; bayer <= bayerEnd - 2; bayer += 2, rgb += 6)
            {
                t0 = (bayer[0] + bayer[2] + bayer[bayerStep * 2] +
                      bayer[bayerStep * 2 + 2] + 2) >>
                     2;
                t1 = (bayer[1] + bayer[bayerStep] +
                      bayer[bayerStep + 2] + bayer[bayerStep * 2 + 1] +
                      2) >>
                     2;
                rgb[-1] = (uint8_t)t0;
                rgb[0] = (uint8_t)t1;
                rgb[1] = bayer[bayerStep + 1];

                t0 = (bayer[2] + bayer[bayerStep * 2 + 2] + 1) >> 1;
                t1 = (bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                      1) >>
                     1;
                rgb[2] = (uint8_t)t0;
                rgb[3] = bayer[bayerStep + 2];
                rgb[4] = (uint8_t)t1;
            }
        }
        else
        {
            for (; bayer <= bayerEnd - 2; bayer += 2, rgb += 6)
            {
                t0 = (bayer[0] + bayer[2] + bayer[bayerStep * 2] +
                      bayer[bayerStep * 2 + 2] + 2) >>
                     2;
                t1 = (bayer[1] + bayer[bayerStep] +
                      bayer[bayerStep + 2] + bayer[bayerStep * 2 + 1] +
                      2) >>
                     2;
                rgb[1] = (uint8_t)t0;
                rgb[0] = (uint8_t)t1;
                rgb[-1] = bayer[bayerStep + 1];

                t0 = (bayer[2] + bayer[bayerStep * 2 + 2] + 1) >> 1;
                t1 = (bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                      1) >>
                     1;
                rgb[4] = (uint8_t)t0;
                rgb[3] = bayer[bayerStep + 2];
                rgb[2] = (uint8_t)t1;
            }
        }

        if (bayer < bayerEnd)
        {
            t0 = (bayer[0] + bayer[2] + bayer[bayerStep * 2] +
                  bayer[bayerStep * 2 + 2] + 2) >>
                 2;
            t1 = (bayer[1] + bayer[bayerStep] +
                  bayer[bayerStep + 2] + bayer[bayerStep * 2 + 1] +
                  2) >>
                 2;
            rgb[-blue] = (uint8_t)t0;
            rgb[0] = (uint8_t)t1;
            rgb[blue] = bayer[bayerStep + 1];
            bayer++;
            rgb += 3;
        }

        bayer -= width;
        rgb -= width * 3;

        blue = -blue;
        start_with_green = !start_with_green;
    }
    return 0;
}
int bayerNearest(const uint8_t *bayer, uint8_t *rgb888, int width, int height, int tile)
{
    int i, j;
    int bayerlineWidth = width;
    int rgblineWidth = width * 3;
    int rgbSize = width * height * 3;
    int isStartGreen = (tile == IMAGE_FORMAT_RAW8_GBRG || tile == IMAGE_FORMAT_RAW8_GRBG) ? 1 : 0;
    int isRedFirst = (tile == IMAGE_FORMAT_RAW8_RGGB || tile == IMAGE_FORMAT_RAW8_GRBG) ? 1 : 0;
    // add black border

    // left
    for (i = (rgblineWidth - 3); i < rgbSize; i += (rgblineWidth - 3))
    {
        rgb888[i++] = 0;
        rgb888[i++] = 0;
        rgb888[i++] = 0;
    }

    // bottom
    memset(rgb888 + (height - 1) * rgblineWidth, 8, rgbSize - (height - 1) * rgblineWidth);

    for (; height--;)
    {
        if (isStartGreen)
        {
            if (isRedFirst)
            {
                rgb888[0] = bayer[1];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[width];
            }
            else
            {
                rgb888[0] = bayer[width];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[1];
            }
            rgb888 += 3;
            bayer++;
        }

        for (i = 0; i <= width - 2 - isStartGreen; i += 2)
        {
            if (isRedFirst)
            {
                rgb888[0] = bayer[0];
                rgb888[1] = bayer[width];
                rgb888[2] = bayer[width + 1];
                rgb888 += 3;
                bayer++;

                rgb888[0] = bayer[1];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[width];
                rgb888 += 3;
                bayer++;
            }
            else
            {
                rgb888[0] = bayer[width + 1];
                rgb888[1] = bayer[width];
                rgb888[2] = bayer[0];
                rgb888 += 3;
                bayer++;

                rgb888[0] = bayer[width];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[1];
                rgb888 += 3;
                bayer++;
            }
        }

        if (i < width)
        {
            if (isRedFirst)
            {
                rgb888[0] = bayer[0];
                rgb888[1] = bayer[width];
                rgb888[2] = bayer[-1];
            }
            else
            {
                rgb888[0] = bayer[width];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[-1];
            }
            rgb888 += 3;
            bayer++;
        }
        isStartGreen = !isStartGreen;
        isRedFirst = !isRedFirst;
    }

    return 0;
}
int bayerHQLinear(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile)
{
    const int bayerStep = sx;
    const int rgbStep = 3 * sx;
    int width = sx;
    int height = sy;
    int blue = tile == IMAGE_FORMAT_RAW8_BGGR || tile == IMAGE_FORMAT_RAW8_GBRG ? -1 : 1;
    int start_with_green = tile == IMAGE_FORMAT_RAW8_GBRG || tile == IMAGE_FORMAT_RAW8_GRBG;

    ClearBorders(rgb, sx, sy, 2);
    rgb += 2 * rgbStep + 6 + 1;
    height -= 4;
    width -= 4;

    /* We begin with a (+1 line,+1 column) offset with respect to bilinear decoding, so start_with_green is the same, but blue is opposite */
    blue = -blue;

    for (; height--; bayer += bayerStep, rgb += rgbStep)
    {
        int t0, t1;
        const uint8_t *bayerEnd = bayer + width;
        const int bayerStep2 = bayerStep * 2;
        const int bayerStep3 = bayerStep * 3;
        const int bayerStep4 = bayerStep * 4;

        if (start_with_green)
        {
            /* at green pixel */
            rgb[0] = bayer[bayerStep2 + 2];
            t0 = rgb[0] * 5 + ((bayer[bayerStep + 2] + bayer[bayerStep3 + 2]) << 2) - bayer[2] - bayer[bayerStep + 1] - bayer[bayerStep + 3] - bayer[bayerStep3 + 1] - bayer[bayerStep3 + 3] - bayer[bayerStep4 + 2] + ((bayer[bayerStep2] + bayer[bayerStep2 + 4] + 1) >> 1);
            t1 = rgb[0] * 5 +
                 ((bayer[bayerStep2 + 1] + bayer[bayerStep2 + 3]) << 2) - bayer[bayerStep2] - bayer[bayerStep + 1] - bayer[bayerStep + 3] - bayer[bayerStep3 + 1] - bayer[bayerStep3 + 3] - bayer[bayerStep2 + 4] + ((bayer[2] + bayer[bayerStep4 + 2] + 1) >> 1);
            t0 = (t0 + 4) >> 3;
            CLIP(t0, rgb[-blue]);
            t1 = (t1 + 4) >> 3;
            CLIP(t1, rgb[blue]);
            bayer++;
            rgb += 3;
        }

        if (blue > 0)
        {
            for (; bayer <= bayerEnd - 2; bayer += 2, rgb += 6)
            {
                /* B at B */
                rgb[1] = bayer[bayerStep2 + 2];
                /* R at B */
                t0 = ((bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                       bayer[bayerStep3 + 1] + bayer[bayerStep3 + 3])
                      << 1) -
                     (((bayer[2] + bayer[bayerStep2] +
                        bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) *
                           3 +
                       1) >>
                      1) +
                     rgb[1] * 6;
                /* G at B */
                t1 = ((bayer[bayerStep + 2] + bayer[bayerStep2 + 1] +
                       bayer[bayerStep2 + 3] + bayer[bayerStep3 + 2])
                      << 1) -
                     (bayer[2] + bayer[bayerStep2] +
                      bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) +
                     (rgb[1] << 2);
                t0 = (t0 + 4) >> 3;
                CLIP(t0, rgb[-1]);
                t1 = (t1 + 4) >> 3;
                CLIP(t1, rgb[0]);
                /* at green pixel */
                rgb[3] = bayer[bayerStep2 + 3];
                t0 = rgb[3] * 5 + ((bayer[bayerStep + 3] + bayer[bayerStep3 + 3]) << 2) - bayer[3] - bayer[bayerStep + 2] - bayer[bayerStep + 4] - bayer[bayerStep3 + 2] - bayer[bayerStep3 + 4] - bayer[bayerStep4 + 3] +
                     ((bayer[bayerStep2 + 1] + bayer[bayerStep2 + 5] +
                       1) >>
                      1);
                t1 = rgb[3] * 5 +
                     ((bayer[bayerStep2 + 2] + bayer[bayerStep2 + 4]) << 2) - bayer[bayerStep2 + 1] - bayer[bayerStep + 2] - bayer[bayerStep + 4] - bayer[bayerStep3 + 2] - bayer[bayerStep3 + 4] - bayer[bayerStep2 + 5] + ((bayer[3] + bayer[bayerStep4 + 3] + 1) >> 1);
                t0 = (t0 + 4) >> 3;
                CLIP(t0, rgb[2]);
                t1 = (t1 + 4) >> 3;
                CLIP(t1, rgb[4]);
            }
        }
        else
        {
            for (; bayer <= bayerEnd - 2; bayer += 2, rgb += 6)
            {
                /* R at R */
                rgb[-1] = bayer[bayerStep2 + 2];
                /* B at R */
                t0 = ((bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                       bayer[bayerStep3 + 1] + bayer[bayerStep3 + 3])
                      << 1) -
                     (((bayer[2] + bayer[bayerStep2] +
                        bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) *
                           3 +
                       1) >>
                      1) +
                     rgb[-1] * 6;
                /* G at R */
                t1 = ((bayer[bayerStep + 2] + bayer[bayerStep2 + 1] +
                       bayer[bayerStep2 + 3] + bayer[bayerStep * 3 + 2])
                      << 1) -
                     (bayer[2] + bayer[bayerStep2] +
                      bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) +
                     (rgb[-1] << 2);
                t0 = (t0 + 4) >> 3;
                CLIP(t0, rgb[1]);
                t1 = (t1 + 4) >> 3;
                CLIP(t1, rgb[0]);

                /* at green pixel */
                rgb[3] = bayer[bayerStep2 + 3];
                t0 = rgb[3] * 5 + ((bayer[bayerStep + 3] + bayer[bayerStep3 + 3]) << 2) - bayer[3] - bayer[bayerStep + 2] - bayer[bayerStep + 4] - bayer[bayerStep3 + 2] - bayer[bayerStep3 + 4] - bayer[bayerStep4 + 3] +
                     ((bayer[bayerStep2 + 1] + bayer[bayerStep2 + 5] +
                       1) >>
                      1);
                t1 = rgb[3] * 5 +
                     ((bayer[bayerStep2 + 2] + bayer[bayerStep2 + 4]) << 2) - bayer[bayerStep2 + 1] - bayer[bayerStep + 2] - bayer[bayerStep + 4] - bayer[bayerStep3 + 2] - bayer[bayerStep3 + 4] - bayer[bayerStep2 + 5] + ((bayer[3] + bayer[bayerStep4 + 3] + 1) >> 1);
                t0 = (t0 + 4) >> 3;
                CLIP(t0, rgb[4]);
                t1 = (t1 + 4) >> 3;
                CLIP(t1, rgb[2]);
            }
        }

        if (bayer < bayerEnd)
        {
            /* B at B */
            rgb[blue] = bayer[bayerStep2 + 2];
            /* R at B */
            t0 = ((bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                   bayer[bayerStep3 + 1] + bayer[bayerStep3 + 3])
                  << 1) -
                 (((bayer[2] + bayer[bayerStep2] +
                    bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) *
                       3 +
                   1) >>
                  1) +
                 rgb[blue] * 6;
            /* G at B */
            t1 = (((bayer[bayerStep + 2] + bayer[bayerStep2 + 1] +
                    bayer[bayerStep2 + 3] + bayer[bayerStep3 + 2]))
                  << 1) -
                 (bayer[2] + bayer[bayerStep2] +
                  bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) +
                 (rgb[blue] << 2);
            t0 = (t0 + 4) >> 3;
            CLIP(t0, rgb[-blue]);
            t1 = (t1 + 4) >> 3;
            CLIP(t1, rgb[0]);
            bayer++;
            rgb += 3;
        }

        bayer -= width;
        rgb -= width * 3;

        blue = -blue;
        start_with_green = !start_with_green;
    }

    return 0;
}
int bayerEdgeSense(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile)
{
    uint8_t *outR, *outG, *outB;
    int i3, j3, base;
    int i, j;
    int dh, dv;
    int tmp;
    int sx3 = sx * 3;

    // sx and sy should be even
    switch (tile)
    {
    case IMAGE_FORMAT_RAW8_GRBG:
    case IMAGE_FORMAT_RAW8_BGGR:
        outR = &rgb[0];
        outG = &rgb[1];
        outB = &rgb[2];
        break;
    case IMAGE_FORMAT_RAW8_GBRG:
    case IMAGE_FORMAT_RAW8_RGGB:
        outR = &rgb[2];
        outG = &rgb[1];
        outB = &rgb[0];
        break;
    default:
        return -1;
    }

    switch (tile)
    {
    case IMAGE_FORMAT_RAW8_GRBG: //---------------------------------------------------------
    case IMAGE_FORMAT_RAW8_GBRG:
        // copy original RGB data to output images
        for (i = 0, i3 = 0; i < sy * sx; i += (sx << 1), i3 += (sx3 << 1))
        {
            for (j = 0, j3 = 0; j < sx; j += 2, j3 += 6)
            {
                base = i3 + j3;
                outG[base] = bayer[i + j];
                outG[base + sx3 + 3] = bayer[i + j + sx + 1];
                outR[base + 3] = bayer[i + j + 1];
                outB[base + sx3] = bayer[i + j + sx];
            }
        }
        // process GREEN channel
        for (i3 = 3 * sx3; i3 < (sy - 2) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 6; j3 < sx3 - 9; j3 += 6)
            {
                base = i3 + j3;
                dh = abs(((outB[base - 6] +
                           outB[base + 6]) >>
                          1) -
                         outB[base]);
                dv = abs(((outB[base - (sx3 << 1)] +
                           outB[base + (sx3 << 1)]) >>
                          1) -
                         outB[base]);
                tmp = (((outG[base - 3] + outG[base + 3]) >> 1) * (dh <= dv) +
                       ((outG[base - sx3] + outG[base + sx3]) >> 1) * (dh > dv));
                // tmp = (dh==dv) ? tmp>>1 : tmp;
                CLIP(tmp, outG[base]);
            }
        }

        for (i3 = 2 * sx3; i3 < (sy - 3) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 9; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                dh = abs(((outR[base - 6] +
                           outR[base + 6]) >>
                          1) -
                         outR[base]);
                dv = abs(((outR[base - (sx3 << 1)] +
                           outR[base + (sx3 << 1)]) >>
                          1) -
                         outR[base]);
                tmp = (((outG[base - 3] + outG[base + 3]) >> 1) * (dh <= dv) +
                       ((outG[base - sx3] + outG[base + sx3]) >> 1) * (dh > dv));
                // tmp = (dh==dv) ? tmp>>1 : tmp;
                CLIP(tmp, outG[base]);
            }
        }
        // process RED channel
        for (i3 = 0; i3 < (sy - 1) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 6; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - 3] -
                        outG[base - 3] +
                        outR[base + 3] -
                        outG[base + 3]) >>
                       1);
                CLIP(tmp, outR[base]);
            }
        }
        for (i3 = sx3; i3 < (sy - 2) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 3; j3 < sx3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - sx3] -
                        outG[base - sx3] +
                        outR[base + sx3] -
                        outG[base + sx3]) >>
                       1);
                CLIP(tmp, outR[base]);
            }
            for (j3 = 6; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - sx3 - 3] -
                        outG[base - sx3 - 3] +
                        outR[base - sx3 + 3] -
                        outG[base - sx3 + 3] +
                        outR[base + sx3 - 3] -
                        outG[base + sx3 - 3] +
                        outR[base + sx3 + 3] -
                        outG[base + sx3 + 3]) >>
                       2);
                CLIP(tmp, outR[base]);
            }
        }

        // process BLUE channel
        for (i3 = sx3; i3 < sy * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 3; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - 3] -
                        outG[base - 3] +
                        outB[base + 3] -
                        outG[base + 3]) >>
                       1);
                CLIP(tmp, outB[base]);
            }
        }
        for (i3 = 2 * sx3; i3 < (sy - 1) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 0; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - sx3] -
                        outG[base - sx3] +
                        outB[base + sx3] -
                        outG[base + sx3]) >>
                       1);
                CLIP(tmp, outB[base]);
            }
            for (j3 = 3; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - sx3 - 3] -
                        outG[base - sx3 - 3] +
                        outB[base - sx3 + 3] -
                        outG[base - sx3 + 3] +
                        outB[base + sx3 - 3] -
                        outG[base + sx3 - 3] +
                        outB[base + sx3 + 3] -
                        outG[base + sx3 + 3]) >>
                       2);
                CLIP(tmp, outB[base]);
            }
        }
        break;

    case IMAGE_FORMAT_RAW8_BGGR: //---------------------------------------------------------
    case IMAGE_FORMAT_RAW8_RGGB:
        // copy original RGB data to output images
        for (i = 0, i3 = 0; i < sy * sx; i += (sx << 1), i3 += (sx3 << 1))
        {
            for (j = 0, j3 = 0; j < sx; j += 2, j3 += 6)
            {
                base = i3 + j3;
                outB[base] = bayer[i + j];
                outR[base + sx3 + 3] = bayer[i + sx + (j + 1)];
                outG[base + 3] = bayer[i + j + 1];
                outG[base + sx3] = bayer[i + sx + j];
            }
        }
        // process GREEN channel
        for (i3 = 2 * sx3; i3 < (sy - 2) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 6; j3 < sx3 - 9; j3 += 6)
            {
                base = i3 + j3;
                dh = abs(((outB[base - 6] +
                           outB[base + 6]) >>
                          1) -
                         outB[base]);
                dv = abs(((outB[base - (sx3 << 1)] +
                           outB[base + (sx3 << 1)]) >>
                          1) -
                         outB[base]);
                tmp = (((outG[base - 3] + outG[base + 3]) >> 1) * (dh <= dv) +
                       ((outG[base - sx3] + outG[base + sx3]) >> 1) * (dh > dv));
                // tmp = (dh==dv) ? tmp>>1 : tmp;
                CLIP(tmp, outG[base]);
            }
        }
        for (i3 = 3 * sx3; i3 < (sy - 3) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 9; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                dh = abs(((outR[base - 6] +
                           outR[base + 6]) >>
                          1) -
                         outR[base]);
                dv = abs(((outR[base - (sx3 << 1)] +
                           outR[base + (sx3 << 1)]) >>
                          1) -
                         outR[base]);
                tmp = (((outG[base - 3] + outG[base + 3]) >> 1) * (dh <= dv) +
                       ((outG[base - sx3] + outG[base + sx3]) >> 1) * (dh > dv));
                // tmp = (dh==dv) ? tmp>>1 : tmp;
                CLIP(tmp, outG[base]);
            }
        }
        // process RED channel
        for (i3 = sx3; i3 < (sy - 1) * sx3; i3 += (sx3 << 1))
        { // G-points (1/2)
            for (j3 = 6; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - 3] -
                        outG[base - 3] +
                        outR[base + 3] -
                        outG[base + 3]) >>
                       1);
                CLIP(tmp, outR[base]);
            }
        }
        for (i3 = 2 * sx3; i3 < (sy - 2) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 3; j3 < sx3; j3 += 6)
            { // G-points (2/2)
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - sx3] -
                        outG[base - sx3] +
                        outR[base + sx3] -
                        outG[base + sx3]) >>
                       1);
                CLIP(tmp, outR[base]);
            }
            for (j3 = 6; j3 < sx3 - 3; j3 += 6)
            { // B-points
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - sx3 - 3] -
                        outG[base - sx3 - 3] +
                        outR[base - sx3 + 3] -
                        outG[base - sx3 + 3] +
                        outR[base + sx3 - 3] -
                        outG[base + sx3 - 3] +
                        outR[base + sx3 + 3] -
                        outG[base + sx3 + 3]) >>
                       2);
                CLIP(tmp, outR[base]);
            }
        }

        // process BLUE channel
        for (i = 0, i3 = 0; i < sy * sx; i += (sx << 1), i3 += (sx3 << 1))
        {
            for (j = 1, j3 = 3; j < sx - 2; j += 2, j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - 3] -
                        outG[base - 3] +
                        outB[base + 3] -
                        outG[base + 3]) >>
                       1);
                CLIP(tmp, outB[base]);
            }
        }
        for (i3 = sx3; i3 < (sy - 1) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 0; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - sx3] -
                        outG[base - sx3] +
                        outB[base + sx3] -
                        outG[base + sx3]) >>
                       1);
                CLIP(tmp, outB[base]);
            }
            for (j3 = 3; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - sx3 - 3] -
                        outG[base - sx3 - 3] +
                        outB[base - sx3 + 3] -
                        outG[base - sx3 + 3] +
                        outB[base + sx3 - 3] -
                        outG[base + sx3 - 3] +
                        outB[base + sx3 + 3] -
                        outG[base + sx3 + 3]) >>
                       2);
                CLIP(tmp, outB[base]);
            }
        }
        break;
    }

    ClearBorders(rgb, sx, sy, 3);

    return 0;
}
int getRAWValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int raw_format)
{
    LOG_CHECK_COND_RETURN(src == nullptr, -1, "src is nullptr");
    if (isRAWFormat((ImgFormat)raw_format) == false)
    {
        LOGE("only support YUV formats to get");
        return -1;
    }
    switch (raw_format)
    {
    case IMAGE_FORMAT_RAW8_RGGB:
        /* code */
        break;
    case IMAGE_FORMAT_RAW8_GRBG:
        /* code */
        break;
    case IMAGE_FORMAT_RAW8_BGGR:
        /* code */
        break;
    case IMAGE_FORMAT_RAW8_GBRG:
        /* code */
        break;
    default:
        break;
    }
#if 0
    if(raw_format==IMAGE_FORMAT_RAW8_RGGB)
    {
        if(p_pos.x==0)
        {
            if(p_pos.y==0)
            {
                p_value.a=255;

                unsigned int rggb_r0=*src;
                unsigned int rggb_g0=*(src+1);
                unsigned int rggb_g1=*(src+width);
                unsigned int rggb_b0=*(src+width+1);
                p_value.x=rggb_r0;
                p_value.y=(rggb_g0+rggb_g1)/2;
                p_value.z=rggb_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int rggb_r0=*(src+(p_pos.y-1)*width);
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+1);
                unsigned int rggb_g1=*(src+p_pos.y*width);
                unsigned int rggb_b0=*(src+p_pos.y*width+1);
                p_value.x=rggb_r0;
                p_value.y=(rggb_g0+rggb_g1)/2;
                p_value.z=rggb_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int rggb_g1=*(src+p_pos.y*width);
                    unsigned int rggb_r0=*(src+(p_pos.y-1)*width);
                    unsigned int rggb_r1=*(src+(p_pos.y+1)*width);
                    unsigned int rggb_b0=*(src+p_pos.y*width+1);
                    unsigned int rggb_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int rggb_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(rggb_r1+rggb_r0)/2;
                    p_value.y=(rggb_g1+rggb_g2+rggb_g0)/3;
                    p_value.z=rggb_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int rggb_r0=*(src+p_pos.y*width);
                    unsigned int rggb_g0=*(src+(p_pos.y-1)*width);
                    unsigned int rggb_g2=*(src+(p_pos.y+1)*width);
                    unsigned int rggb_g1=*(src+p_pos.y*width+1);
                    unsigned int rggb_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int rggb_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=rggb_r0;
                    p_value.y=(rggb_g1+rggb_g2+rggb_g0)/3;
                    p_value.z=(rggb_b1+rggb_b0)/2;
                }

            }

        }
        else if(p_pos.x==(width-1))
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int rggb_r0=*(src+p_pos.x-1);
                unsigned int rggb_g0=*(src+p_pos.x);
                unsigned int rggb_g1=*(src+(p_pos.x+1)*width-1);
                unsigned int rggb_b0=*(src+p_pos.x+width);
                p_value.x=rggb_r0;
                p_value.y=(rggb_g1+rggb_g0)/2;
                p_value.z=rggb_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int rggb_r0=*(src+(p_pos.y-1)*width-1);
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width);
                unsigned int rggb_g1=*(src+p_pos.y*width-1);
                unsigned int rggb_b0=*(src+p_pos.y*width);
                p_value.x=rggb_r0;
                p_value.y=(rggb_g1+rggb_g0)/2;
                p_value.z=rggb_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int rggb_g1=*(src+p_pos.y*width);
                    unsigned int rggb_r0=*(src+(p_pos.y-1)*width);
                    unsigned int rggb_r1=*(src+(p_pos.y+1)*width);
                    unsigned int rggb_b0=*(src+p_pos.y*width+1);
                    unsigned int rggb_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int rggb_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(rggb_r1+rggb_r0)/2;
                    p_value.y=(rggb_g1+rggb_g2+rggb_g0)/3;
                    p_value.z=rggb_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int rggb_r0=*(src+p_pos.y*width);
                    unsigned int rggb_g0=*(src+(p_pos.y-1)*width);
                    unsigned int rggb_g2=*(src+(p_pos.y+1)*width);
                    unsigned int rggb_g1=*(src+p_pos.y*width+1);
                    unsigned int rggb_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int rggb_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=rggb_r0;
                    p_value.y=(rggb_g1+rggb_g2+rggb_g0)/3;
                    p_value.z=(rggb_b1+rggb_b0)/2;
                }

            }
        }
        else
        {
            if((p_pos.x%2==0)&&(p_pos.y%2==0))
            {
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int rggb_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int rggb_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int rggb_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int rggb_b0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int rggb_b1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int rggb_b2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int rggb_b3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int rggb_r0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x =  rggb_r0;
                p_value.y = (rggb_g1 + rggb_g2 + rggb_g3 + rggb_g0) / 4;
                p_value.z = (rggb_b1 + rggb_b2 + rggb_b3 + rggb_b0) / 4;
            }
            else if((p_pos.x%2==0)&&(p_pos.y%2==1))
            {
                unsigned int rggb_r0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int rggb_r1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int rggb_b0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int rggb_b1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int rggb_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int rggb_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int rggb_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int rggb_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (rggb_r1+rggb_r0)/2;
                p_value.y = (rggb_g0+rggb_g1 + rggb_g2 + rggb_g3 + rggb_g4) / 5;
                p_value.z = (rggb_b1 + rggb_b0 ) / 2;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==0))
            {
                unsigned int rggb_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int rggb_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int rggb_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int rggb_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int rggb_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int rggb_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int rggb_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int rggb_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (rggb_r1+rggb_r0)/2;
                p_value.y = (rggb_g0+rggb_g1 + rggb_g2 + rggb_g3 + rggb_g4) / 5;
                p_value.z = (rggb_b1 + rggb_b0 ) / 2;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==1))
            {
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int rggb_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int rggb_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int rggb_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int rggb_r0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int rggb_r1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int rggb_r2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int rggb_r3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int rggb_b0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (rggb_r1 + rggb_r2 + rggb_r3 + rggb_r0) / 4;
                p_value.y = (rggb_g1 + rggb_g2 + rggb_g3 + rggb_g0) / 4;
                p_value.z = rggb_b0;
            }
        }
    }
    else if(raw_format==IMAGE_FORMAT_RAW8_GRBG)
    {
        if(p_pos.x==0)
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int grbg_g0=*src;
                unsigned int grbg_r0=*(src+1);
                unsigned int grbg_b0=*(src+width);
                unsigned int grbg_g1=*(src+width+1);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g0+grbg_g1)/2;
                p_value.z=grbg_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width+1);
                unsigned int grbg_b0=*(src+p_pos.y*width);
                unsigned int grbg_g1=*(src+p_pos.y*width+1);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g0+grbg_g1)/2;
                p_value.z=grbg_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int grbg_r0=*(src+p_pos.y*width);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_g1=*(src+p_pos.y*width+1);
                    unsigned int grbg_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=grbg_r0;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=(grbg_b1+grbg_b0)/2;
                }
                else{
                    p_value.a=255;
                    unsigned int grbg_g1=*(src+p_pos.y*width);
                    unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_r1=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_b0=*(src+p_pos.y*width+1);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(grbg_r1+grbg_r0)/2;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=grbg_b0;
                }

            }

        }
        else if(p_pos.x==(width-1))
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+p_pos.x-1);
                unsigned int grbg_r0=*(src+p_pos.x);
                unsigned int grbg_b0=*(src+(p_pos.x+width-1));
                unsigned int grbg_g1=*(src+p_pos.x+width);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g1+grbg_g0)/2;
                p_value.z=grbg_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width-1);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                unsigned int grbg_b0=*(src+p_pos.y*width-1);
                unsigned int grbg_g1=*(src+p_pos.y*width);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g1+grbg_g0)/2;
                p_value.z=grbg_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int grbg_r0=*(src+p_pos.y*width);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_g1=*(src+p_pos.y*width+1);
                    unsigned int grbg_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=grbg_r0;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=(grbg_b1+grbg_b0)/2;

                }
                else{
                    p_value.a=255;
                    unsigned int grbg_g1=*(src+p_pos.y*width);
                    unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_r1=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_b0=*(src+p_pos.y*width+1);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(grbg_r1+grbg_r0)/2;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=grbg_b0;
                }

            }
        }
        else
        {
            if((p_pos.x%2==0)&&(p_pos.y%2==0))
            {

                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1+grbg_r0)/2;
                p_value.y = (grbg_g0+grbg_g1 + grbg_g2 + grbg_g3 + grbg_g4) / 5;
                p_value.z = (grbg_b1 + grbg_b0 ) / 2;

            }
            else if((p_pos.x%2==0)&&(p_pos.y%2==1))
            {
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_r2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_r3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_b0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1 + grbg_r2 + grbg_r3 + grbg_r0) / 4;
                p_value.y = (grbg_g1 + grbg_g2 + grbg_g3 + grbg_g0) / 4;
                p_value.z = grbg_b0;

            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==0))
            {
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_b1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_b2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_b3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_r0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x =  grbg_r0;
                p_value.y = (grbg_g1 + grbg_g2 + grbg_g3 + grbg_g0) / 4;
                p_value.z = (grbg_b1 + grbg_b2 + grbg_b3 + grbg_b0) / 4;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==1))
            {
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_r1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_b0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_b1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1+grbg_r0)/2;
                p_value.y = (grbg_g0+grbg_g1 + grbg_g2 + grbg_g3 + grbg_g4) / 5;
                p_value.z = (grbg_b1 + grbg_b0 ) / 2;
            }
        }
    }
    else if(raw_format==IMAGE_FORMAT_RAW8_BGGR)
    {
     if(p_pos.x==0)
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int bggr_b0=*src;
                unsigned int bggr_g0=*(src+1);
                unsigned int bggr_g1=*(src+width);
                unsigned int bggr_r0=*(src+width+1);
                p_value.x=bggr_r0;
                p_value.y=(bggr_g0+bggr_g1)/2;
                p_value.z=bggr_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int bggr_b0=*(src+(p_pos.y-1)*width);
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+1);
                unsigned int bggr_g1=*(src+p_pos.y*width);
                unsigned int bggr_r0=*(src+p_pos.y*width+1);
                p_value.x=bggr_r0;
                p_value.y=(bggr_g0+bggr_g1)/2;
                p_value.z=bggr_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int bggr_r0=*(src+p_pos.y*width);
                    unsigned int bggr_g0=*(src+(p_pos.y-1)*width);
                    unsigned int bggr_g2=*(src+(p_pos.y+1)*width);
                    unsigned int bggr_g1=*(src+p_pos.y*width+1);
                    unsigned int bggr_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int bggr_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=bggr_r0;
                    p_value.y=(bggr_g1+bggr_g2+bggr_g0)/3;
                    p_value.z=(bggr_b1+bggr_b0)/2;

                }
                else{
                    p_value.a=255;
                    unsigned int bggr_g1=*(src+p_pos.y*width);
                    unsigned int bggr_b0=*(src+(p_pos.y-1)*width);
                    unsigned int bggr_b1=*(src+(p_pos.y+1)*width);
                    unsigned int bggr_r0=*(src+p_pos.y*width+1);
                    unsigned int bggr_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int bggr_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=bggr_r0;
                    p_value.y=(bggr_g1+bggr_g2+bggr_g0)/3;
                    p_value.z=bggr_b0;
                }

            }

        }
        else if(p_pos.x==(width-1))
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int bggr_r0=*(src+p_pos.x-1);
                unsigned int bggr_g0=*(src+p_pos.x);
                unsigned int bggr_g1=*(src+(p_pos.x+1)*width-1);
                unsigned int bggr_b0=*(src+p_pos.x+width);
                p_value.x=bggr_r0;
                p_value.y=(bggr_g1+bggr_g0)/2;
                p_value.z=bggr_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int bggr_b0=*(src+(p_pos.y-1)*width-1);
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width);
                unsigned int bggr_g1=*(src+p_pos.y*width-1);
                unsigned int bggr_r0=*(src+p_pos.y*width);
                p_value.x=bggr_r0;
                p_value.y=(bggr_g1+bggr_g0)/2;
                p_value.z=bggr_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int bggr_g1=*(src+p_pos.y*width);
                    unsigned int bggr_r0=*(src+(p_pos.y-1)*width);
                    unsigned int bggr_r1=*(src+(p_pos.y+1)*width);
                    unsigned int bggr_b0=*(src+p_pos.y*width+1);
                    unsigned int bggr_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int bggr_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(bggr_r1+bggr_r0)/2;
                    p_value.y=(bggr_g1+bggr_g2+bggr_g0)/3;
                    p_value.z=bggr_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int bggr_r0=*(src+p_pos.y*width);
                    unsigned int bggr_g0=*(src+(p_pos.y-1)*width);
                    unsigned int bggr_g2=*(src+(p_pos.y+1)*width);
                    unsigned int bggr_g1=*(src+p_pos.y*width+1);
                    unsigned int bggr_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int bggr_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=bggr_r0;
                    p_value.y=(bggr_g1+bggr_g2+bggr_g0)/3;
                    p_value.z=(bggr_b1+bggr_b0)/2;
                }

            }
        }
        else
        {
            if((p_pos.x%2==0)&&(p_pos.y%2==0))
            {
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int bggr_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int bggr_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int bggr_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int bggr_r0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int bggr_r1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int bggr_r2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int bggr_r3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int bggr_b0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (bggr_r1 + bggr_r2 + bggr_r3 + bggr_r0) / 4;
                p_value.y = (bggr_g1 + bggr_g2 + bggr_g3 + bggr_g0) / 4;
                p_value.z = bggr_b0;
            }
            else if((p_pos.x%2==0)&&(p_pos.y%2==1))
            {
                unsigned int bggr_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int bggr_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int bggr_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int bggr_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int bggr_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int bggr_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int bggr_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int bggr_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (bggr_r1+bggr_r0)/2;
                p_value.y = (bggr_g0+bggr_g1 + bggr_g2 + bggr_g3 + bggr_g4) / 5;
                p_value.z = (bggr_b1 + bggr_b0 ) / 2;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==0))
            {
                unsigned int bggr_r0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int bggr_r1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int bggr_b0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int bggr_b1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int bggr_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int bggr_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int bggr_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int bggr_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (bggr_r1+bggr_r0)/2;
                p_value.y = (bggr_g0+bggr_g1 + bggr_g2 + bggr_g3 + bggr_g4) / 5;
                p_value.z = (bggr_b1 + bggr_b0 ) / 2;

            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==1))
            {

                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int bggr_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int bggr_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int bggr_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int bggr_b0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int bggr_b1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int bggr_b2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int bggr_b3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int bggr_r0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x =  bggr_r0;
                p_value.y = (bggr_g1 + bggr_g2 + bggr_g3 + bggr_g0) / 4;
                p_value.z = (bggr_b1 + bggr_b2 + bggr_b3 + bggr_b0) / 4;

            }
        }
    }
    else if(raw_format==IMAGE_FORMAT_RAW8_GBRG)
    {

        if(p_pos.x==0)
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int grbg_g0=*src;
                unsigned int grbg_b0=*(src+1);
                unsigned int grbg_r0=*(src+width);
                unsigned int grbg_g1=*(src+width+1);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g0+grbg_g1)/2;
                p_value.z=grbg_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+1);
                unsigned int grbg_r0=*(src+p_pos.y*width);
                unsigned int grbg_g1=*(src+p_pos.y*width+1);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g0+grbg_g1)/2;
                p_value.z=grbg_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int grbg_b0=*(src+p_pos.y*width);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_g1=*(src+p_pos.y*width+1);
                    unsigned int grbg_r0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_r1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(grbg_r1+grbg_r0)/2;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=grbg_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int grbg_g1=*(src+p_pos.y*width);
                    unsigned int grbg_b0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_b1=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_r0=*(src+p_pos.y*width+1);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=grbg_r0;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=(grbg_b1+grbg_b0)/2;
                }

            }

        }
        else if(p_pos.x==(width-1))
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+p_pos.x-1);
                unsigned int grbg_r0=*(src+p_pos.x);
                unsigned int grbg_b0=*(src+(p_pos.x+1)*width-1);
                unsigned int grbg_g1=*(src+p_pos.x+width);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g1+grbg_g0)/2;
                p_value.z=grbg_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width-1);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                unsigned int grbg_b0=*(src+p_pos.y*width-1);
                unsigned int grbg_g1=*(src+p_pos.y*width);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g1+grbg_g0)/2;
                p_value.z=grbg_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int grbg_g1=*(src+p_pos.y*width);
                    unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_r1=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_b0=*(src+p_pos.y*width-1);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width-1);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width-1);
                    p_value.x=(grbg_r1+grbg_r0)/2;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=grbg_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int grbg_r0=*(src+p_pos.y*width);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_g1=*(src+p_pos.y*width-1);
                    unsigned int grbg_b0=*(src+(p_pos.y-1)*width-1);
                    unsigned int grbg_b1=*(src+(p_pos.y+1)*width-1);
                    p_value.x=grbg_r0;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=(grbg_b1+grbg_b0)/2;
                }

            }
        }
        else
        {
            if((p_pos.x%2==0)&&(p_pos.y%2==0))
            {

                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1+grbg_r0)/2;
                p_value.y = (grbg_g0+grbg_g1 + grbg_g2 + grbg_g3 + grbg_g4) / 5;
                p_value.z = (grbg_b1 + grbg_b0 ) / 2;
            }
            else if((p_pos.x%2==0)&&(p_pos.y%2==1))
            {
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_r2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_r3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_b0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1 + grbg_r2 + grbg_r3 + grbg_r0) / 4;
                p_value.y = (grbg_g1 + grbg_g2 + grbg_g3 + grbg_g0) / 4;
                p_value.z = grbg_b0;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==0))
            {
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_b1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_b2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_b3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_r0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x =  grbg_r0;
                p_value.y = (grbg_g1 + grbg_g2 + grbg_g3 + grbg_g0) / 4;
                p_value.z = (grbg_b1 + grbg_b2 + grbg_b3 + grbg_b0) / 4;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==1))
            {
                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1+grbg_r0)/2;
                p_value.y = (grbg_g0+grbg_g1 + grbg_g2 + grbg_g3 + grbg_g4) / 5;
                p_value.z = (grbg_b1 + grbg_b0 ) / 2;
            }
        }
    }
    else if(raw_format==IMAGE_FORMAT_RAW10_RGGB)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW10_GRBG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW10_BGGR)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW10_GBRG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW12_RGGB)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW12_GRBG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW12_BGGR)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW12_GBRG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW16_RGGB)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW16_GRBG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW16_BGGR)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW16_GBRG)
    {
    }
    else
    {
        LOGE("not supported raw format %d,%s ",raw_format,mapFormatToString(raw_format).c_str());
        return -1;
    }
#endif
    return 0;
}

int setRAWValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int raw_format)
{
    LOG_CHECK_COND_RETURN(src == nullptr, -1, "src is nullptr");
    if (isRAWFormat((ImgFormat)raw_format) == false)
    {
        LOGE("only support raw formats to set");
        return -1;
    }
#if 1
    if (raw_format == IMAGE_FORMAT_RAW8_RGGB)
    {
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = p_value.x;
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = p_value.y;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = p_value.y;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = p_value.z;
    }
    else if (raw_format == IMAGE_FORMAT_RAW8_GRBG)
    {
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = p_value.y;
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = p_value.x;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = p_value.z;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = p_value.y;
    }
    else if (raw_format == IMAGE_FORMAT_RAW8_BGGR)
    {
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = p_value.z;
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = p_value.y;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = p_value.y;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = p_value.x;
    }
    else if (raw_format == IMAGE_FORMAT_RAW8_GBRG)
    {
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = p_value.y;
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = p_value.z;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = p_value.x;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = p_value.y;
    }
    else if (raw_format == IMAGE_FORMAT_RAW10_RGGB)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (r << 2) | (r >> 6);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 2) | (g >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 2) | (g >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (b << 2) | (b >> 6);
    }
    else if (raw_format == IMAGE_FORMAT_RAW10_GRBG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 2) | (g >> 6);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (r << 2) | (r >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (b << 2) | (b >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 2) | (g >> 6);
    }
    else if (raw_format == IMAGE_FORMAT_RAW10_BGGR)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (b << 2) | (b >> 6);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 2) | (g >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 2) | (g >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (r << 2) | (r >> 6);
    }
    else if (raw_format == IMAGE_FORMAT_RAW10_GBRG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 2) | (g >> 6);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (b << 2) | (b >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (r << 2) | (r >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 2) | (g >> 6);
    }
    else if (raw_format == IMAGE_FORMAT_RAW12_RGGB)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (r << 4) | (r >> 4);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 4) | (g >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 4) | (g >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (b << 4) | (b >> 4);
    }
    else if (raw_format == IMAGE_FORMAT_RAW12_GRBG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 4) | (g >> 4);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (r << 4) | (r >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (b << 4) | (b >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 4) | (g >> 4);
    }
    else if (raw_format == IMAGE_FORMAT_RAW12_BGGR)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (b << 4) | (b >> 4);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 4) | (g >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 4) | (g >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (r << 4) | (r >> 4);
    }
    else if (raw_format == IMAGE_FORMAT_RAW12_GBRG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 4) | (g >> 4);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (b << 4) | (b >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (r << 4) | (r >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 4) | (g >> 4);
    }
    else if (raw_format == IMAGE_FORMAT_RAW16_RGGB)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (r << 8) | r;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 8) | g;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 8) | g;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (b << 8) | b;
    }
    else if (raw_format == IMAGE_FORMAT_RAW16_GRBG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 8) | g;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (r << 8) | r;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (b << 8) | b;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 8) | g;
    }
    else if (raw_format == IMAGE_FORMAT_RAW16_BGGR)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (b << 8) | b;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 8) | g;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 8) | g;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (r << 8) | r;
    }
    else if (raw_format == IMAGE_FORMAT_RAW16_GBRG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 8) | g;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (b << 8) | b;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (r << 8) | r;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 8) | g;
    }
    else
    {
        LOGE("not supported raw format %d,%s ", raw_format, mapFormatToString(raw_format).c_str());
        return -1;
    }
#endif
    return 0;
}
int getYUVValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int yuv_format)
{
    LOG_CHECK_COND_RETURN(src == nullptr, -1, "src is nullptr");
    if (isYUVFormat((ImgFormat)yuv_format) == false)
    {
        LOGE("only support YUV formats to get");
        return -1;
    }
    if (yuv_format == IMAGE_FORMAT_YUV)
    {
        int pix_stride = 3;
        p_value.x = *(src + (p_pos.y * width + p_pos.x) * pix_stride);
        p_value.y = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1);
        p_value.z = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_AYUV)
    {
        int pix_stride = 4;
        p_value.x = *(src + (p_pos.y * width + p_pos.x) * pix_stride);
        p_value.y = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1);
        p_value.z = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2);
        p_value.a = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3);
    }
    else if (yuv_format == IMAGE_FORMAT_444P)
    {
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height * 2 + p_pos.y * width + p_pos.x);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_YV24)
    {
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height * 2 + p_pos.y * width + p_pos.x);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_YV32)
    {
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height * 2 + p_pos.y * width + p_pos.x);
        p_value.a = *(src + width * height * 3 + p_pos.y * width + p_pos.x);
    }
    else if (yuv_format == IMAGE_FORMAT_Y410)
    {
        int pix_stride = 4;
        unsigned char sa = *(src + (p_pos.y * width + p_pos.x) * pix_stride);
        unsigned char sz = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1);
        unsigned char sx = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2);
        unsigned char sy = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3);
        unsigned short a = sa, x = sx, y = sy, z = sz;
        float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        float factor_a = (pow(2, 2) - 1) / (pow(2, 8) - 1);
        unsigned short ta = ((a & 0xc0) >> 6);
        unsigned short tv = ((a & 0x3f) << 4) + ((z & 0xf0) >> 4);
        unsigned short ty = ((z & 0x0f) << 6) + ((x & 0xfc) >> 2);
        unsigned short tu = ((x & 0x03) << 8) + y;
        p_value.a = ta / factor_a;
        p_value.x = ty / factor;
        p_value.y = tu / factor;
        p_value.z = tv / factor;
    }
    else if (yuv_format == IMAGE_FORMAT_Y416)
    {
        int pix_stride = 8;
        unsigned char x0 = *(src + (p_pos.y * width + p_pos.x) * pix_stride);
        unsigned char x1 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1);
        unsigned char y0 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2);
        unsigned char y1 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3);
        unsigned char z0 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 4);
        unsigned char z1 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 5);
        unsigned char a0 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 6);
        unsigned char a1 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 7);
        float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
        p_value.a = ((x0 << 8) + x1) / factor;
        p_value.z = ((y0 << 8) + y1) / factor;
        p_value.x = ((z0 << 8) + z1) / factor;
        p_value.y = ((a0 << 8) + a1) / factor;
    }
    else if (yuv_format == IMAGE_FORMAT_YUY2)
    {
        int pix_stride = 2;
        int index = p_pos.x / 2;
        unsigned char y0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char u0 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char y1 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char v1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            p_value.x = y0;
            p_value.y = u0;
            p_value.z = v1;
            p_value.a = 0xff;
        }
        else
        {
            p_value.x = y1;
            p_value.y = u0;
            p_value.z = v1;
            p_value.a = 0xff;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_VYUY)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char v0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char y0 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char u1 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char y1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            p_value.x = y0;
            p_value.y = u1;
            p_value.z = v0;
            p_value.a = 0xff;
        }
        else
        {
            p_value.x = y1;
            p_value.y = u1;
            p_value.z = v0;
            p_value.a = 0xff;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_YVYU)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char y0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char v0 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char y1 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char u1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            p_value.x = y0;
            p_value.y = u1;
            p_value.z = v0;
            p_value.a = 0xff;
        }
        else
        {
            p_value.x = y1;
            p_value.y = u1;
            p_value.z = v0;
            p_value.a = 0xff;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_P208)
    {
        int pix_stride = 2;
        int index = p_pos.x / 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height + p_pos.y * width + index * pix_stride);
        p_value.z = *(src + width * height + p_pos.y * width + index * pix_stride + 1);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_422H)
    {
        int index = p_pos.x / 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height + p_pos.y * width + index);
        p_value.z = *(src + width * height + p_pos.y * width + index);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_Y210)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char tfx0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char tfx1 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char tfu0 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char tfu1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        unsigned char tsx0 = *(src + (p_pos.y * width + index) * pix_stride + 4);
        unsigned char tsx1 = *(src + (p_pos.y * width + index) * pix_stride + 5);
        unsigned char tsv0 = *(src + (p_pos.y * width + index) * pix_stride + 6);
        unsigned char tsv1 = *(src + (p_pos.y * width + index) * pix_stride + 7);

        unsigned short fx0 = tfx0, fx1 = tfx1, fu0 = tfu0, fu1 = tfu1, sx0 = tsx0, sx1 = tsx1, sv0 = tsv0, sv1 = tsv1;
        unsigned short y0 = (fx0 << 8) + (fx1 & 0xc0);
        unsigned short u0 = (fu0 << 8) + (fu1 & 0xc0);
        unsigned short y1 = (sx0 << 8) + (sx1 & 0xc0);
        unsigned short v1 = (sv0 << 8) + (sv1 & 0xc0);

        float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        p_value.a = 0xff;
        if (p_pos.x % 2)
        {
            p_value.x = y0 / factor;
            p_value.y = u0 / factor;
            p_value.z = v1 / factor;
        }
        else
        {
            p_value.x = y1 / factor;
            p_value.y = u0 / factor;
            p_value.z = v1 / factor;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_Y216)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char tfx0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char tfx1 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char tfu0 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char tfu1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        unsigned char tsx0 = *(src + (p_pos.y * width + index) * pix_stride + 4);
        unsigned char tsx1 = *(src + (p_pos.y * width + index) * pix_stride + 5);
        unsigned char tsv0 = *(src + (p_pos.y * width + index) * pix_stride + 6);
        unsigned char tsv1 = *(src + (p_pos.y * width + index) * pix_stride + 7);

        unsigned short fx0 = tfx0, fx1 = tfx1, fu0 = tfu0, fu1 = tfu1, sx0 = tsx0, sx1 = tsx1, sv0 = tsv0, sv1 = tsv1;
        unsigned short y0 = (fx0 << 8) + fx1;
        unsigned short u0 = (fu0 << 8) + fu1;
        unsigned short y1 = (sx0 << 8) + sx1;
        unsigned short v1 = (sv0 << 8) + sv1;

        float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
        p_value.a = 0xff;
        if (p_pos.x % 2)
        {
            p_value.x = y0 / factor;
            p_value.y = u0 / factor;
            p_value.z = v1 / factor;
        }
        else
        {
            p_value.x = y1 / factor;
            p_value.y = u0 / factor;
            p_value.z = v1 / factor;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_422H)
    {
        int index = p_pos.x / 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + p_pos.y * width + index);
        p_value.y = *(src + width * height + width * height / 2 + p_pos.y * width + index);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_P010)
    {

        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned short y = *((unsigned short *)src + p_pos.y * width + p_pos.x);
        unsigned short u = *((unsigned short *)src + nv_step + nv_index);
        unsigned short v = *((unsigned short *)src + nv_step + nv_index + 1);
        p_value.a = 0xff;
        p_value.x = (y & 0xff00) >> 8;
        p_value.y = (u & 0xff00) >> 8;
        p_value.z = (v & 0xff00) >> 8;
    }
    else if (yuv_format == IMAGE_FORMAT_P016)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned short y = *((unsigned short *)src + p_pos.y * width + p_pos.x);
        unsigned short u = *((unsigned short *)src + nv_step + nv_index);
        unsigned short v = *((unsigned short *)src + nv_step + nv_index + 1);
        p_value.a = 0xff;
        p_value.x = (y & 0xff00) >> 8;
        p_value.y = (u & 0xff00) >> 8;
        p_value.z = (v & 0xff00) >> 8;
    }
    else if (yuv_format == IMAGE_FORMAT_NV12)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + nv_step + nv_index);
        p_value.z = *(src + nv_step + nv_index + 1);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_NV21)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + nv_step + nv_index);
        p_value.z = *(src + nv_step + nv_index + 1);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_YV12)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + nv_index);
        p_value.y = *(src + width * height + width * height / 4 + nv_index);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_I420)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height + nv_index);
        p_value.z = *(src + width * height + width * height / 4 + nv_index);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_I010)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        unsigned char tfy0 = *(src + p_pos.y * width + p_pos.x);
        unsigned char tfy1 = *(src + p_pos.y * width + p_pos.x + 1);

        unsigned char tfu0 = *(src + width * height + nv_index);
        unsigned char tfu1 = *(src + width * height + nv_index + 1);

        unsigned char tfv0 = *(src + width * height + width * height / 4 + nv_index);
        unsigned char tfv1 = *(src + width * height + width * height / 4 + nv_index + 1);
        unsigned short fy0 = tfy0, fy1 = tfy1, fu0 = tfu0, fu1 = tfu1, fv0 = tfv0, fv1 = tfv1;
        unsigned short y0 = (fy0 << 8) + fy1;
        unsigned short u0 = (fu0 << 8) + fu1;
        unsigned short v0 = (fv0 << 8) + fv1;
        float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        p_value.x = y0 / factor;
        p_value.y = u0 / factor;
        p_value.z = v0 / factor;
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_422V)
    {
        int index = p_pos.x / 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + index * width + p_pos.x);
        p_value.y = *(src + width * height + width * height / 2 + index * width + p_pos.x);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_NV11)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width / 2 + (p_pos.x / 4) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + nv_step + nv_index);
        p_value.z = *(src + nv_step + nv_index + 1);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_411P)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width / 4 + (p_pos.x / 4);
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + nv_step + nv_index);
        p_value.z = *(src + nv_step + nv_step / 4 + nv_index);
        p_value.a = 0xff;
    }
    else
    {
        LOGE("not supported yuv format %d,%s", yuv_format, mapFormatToString(yuv_format).c_str());
        return -1;
    }
    return 0;
}
int setRGBValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int rgb_format)
{
    if (isRGBFormat((ImgFormat)rgb_format) == false)
    {
        LOGE("only support RGB formats to set");
        return -1;
    }
    if (rgb_format == IMAGE_FORMAT_RGBA || rgb_format == IMAGE_FORMAT_RGBX)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr) = p_value.x;
        *(pix_ptr + 1) = p_value.y;
        *(pix_ptr + 2) = p_value.z;
        *(pix_ptr + 3) = p_value.a;
    }
    else if (rgb_format == IMAGE_FORMAT_RGB24)
    {
        int pix_stride = 3;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr) = p_value.x;
        *(pix_ptr + 1) = p_value.y;
        *(pix_ptr + 2) = p_value.z;
    }
    else if (rgb_format == IMAGE_FORMAT_BGR24)
    {
        int pix_stride = 3;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr + 2) = p_value.x;
        *(pix_ptr + 1) = p_value.y;
        *(pix_ptr) = p_value.z;
    }
    else if (rgb_format == IMAGE_FORMAT_BGRA || rgb_format == IMAGE_FORMAT_BGRX)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr + 2) = p_value.x;
        *(pix_ptr + 1) = p_value.y;
        *(pix_ptr) = p_value.z;
        *(pix_ptr + 3) = p_value.a;
    }
    else if (rgb_format == IMAGE_FORMAT_ABGR || rgb_format == IMAGE_FORMAT_XBGR)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr + 3) = p_value.x;
        *(pix_ptr + 2) = p_value.y;
        *(pix_ptr + 1) = p_value.z;
        *(pix_ptr) = p_value.a;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB || rgb_format == IMAGE_FORMAT_XRGB)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr + 1) = p_value.x;
        *(pix_ptr + 2) = p_value.y;
        *(pix_ptr + 3) = p_value.z;
        *(pix_ptr) = p_value.a;
    }
    else if (rgb_format == IMAGE_FORMAT_RGBP)
    {
        unsigned char *pix_ptr_r = src + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_g = pix_ptr_r + width * height + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_b = pix_ptr_g + width * height * 2 + p_pos.y * width + p_pos.x;
        *pix_ptr_r = p_value.x;
        *pix_ptr_g = p_value.y;
        *pix_ptr_b = p_value.z;
    }
    else if (rgb_format == IMAGE_FORMAT_BGRP)
    {
        unsigned char *pix_ptr_b = src + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_g = pix_ptr_b + width * height + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_r = pix_ptr_g + width * height * 2 + p_pos.y * width + p_pos.x;
        *pix_ptr_r = p_value.x;
        *pix_ptr_g = p_value.y;
        *pix_ptr_b = p_value.z;
    }
    else if (rgb_format == IMAGE_FORMAT_AR30)
    {
        float factor_xyz = (pow(2, 8) - 1) / (pow(2, 10) - 1);
        float factor_a = (pow(2, 8) - 1) / (pow(2, 2) - 1);
        unsigned short tr = p_value.x / factor_xyz;
        unsigned short tg = p_value.y / factor_xyz;
        unsigned short tb = p_value.z / factor_xyz;
        unsigned short ta = p_value.a / factor_a;
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_a = pix_ptr;
        unsigned char *pix_ptr_r = pix_ptr + 1;
        unsigned char *pix_ptr_g = pix_ptr + 2;
        unsigned char *pix_ptr_b = pix_ptr + 3;
        *pix_ptr_a = ((ta & 0x03) << 6) + ((tr & 0x3f0) >> 4);
        *pix_ptr_r = ((tr & 0x0f) << 4) + ((tg & 0x3c0) >> 6);
        *pix_ptr_g = ((tg & 0x3f) >> 2) + ((tb & 0x300) >> 8);
        *pix_ptr_b = tb & 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_AB30)
    {
        float factor_xyz = (pow(2, 8) - 1) / (pow(2, 10) - 1);
        float factor_a = (pow(2, 8) - 1) / (pow(2, 2) - 1);
        unsigned short tr = p_value.x / factor_xyz;
        unsigned short tg = p_value.y / factor_xyz;
        unsigned short tb = p_value.z / factor_xyz;
        unsigned short ta = p_value.a / factor_a;
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_a = pix_ptr;
        unsigned char *pix_ptr_r = pix_ptr + 1;
        unsigned char *pix_ptr_g = pix_ptr + 2;
        unsigned char *pix_ptr_b = pix_ptr + 3;
        *pix_ptr_a = ((ta & 0x03) << 6) + ((tb & 0x3f0) >> 4);
        *pix_ptr_b = ((tb & 0x0f) << 4) + ((tg & 0x3c0) >> 6);
        *pix_ptr_g = ((tg & 0x3f) >> 2) + ((tr & 0x300) >> 8);
        *pix_ptr_r = tr & 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_RGB565)
    {
        unsigned char tr = p_value.x >> 3;
        unsigned char tg = p_value.y >> 2;
        unsigned char tb = p_value.z >> 3;
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_f = pix_ptr;
        unsigned char *pix_ptr_s = pix_ptr + 1;
        *pix_ptr_s = ((tr & 0x1f) << 3) + ((tg & 0x38) >> 3);
        *pix_ptr_f = ((tg & 0x07) << 5) + (tb & 0x1f);
    }
    else if (rgb_format == IMAGE_FORMAT_BGR565)
    {
        unsigned char tr = p_value.x >> 3;
        unsigned char tg = p_value.y >> 2;
        unsigned char tb = p_value.z >> 3;
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_f = pix_ptr;
        unsigned char *pix_ptr_s = pix_ptr + 1;
        *pix_ptr_s = ((tb & 0x1f) << 3) + ((tg & 0x38) >> 3);
        *pix_ptr_f = ((tg & 0x07) << 5) + (tr & 0x1f);
    }

    else if (rgb_format == IMAGE_FORMAT_A1RGB5 || rgb_format == IMAGE_FORMAT_X1RGB5)
    {
        unsigned char ta = (p_value.a == 0xff ? 1 : 0);
        unsigned char tr = p_value.x >> 3;
        unsigned char tg = p_value.y >> 3;
        unsigned char tb = p_value.z >> 3;
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_f = pix_ptr;
        unsigned char *pix_ptr_s = pix_ptr + 1;
        *pix_ptr_s = ((tb & 0x1f) << 3) + ((tg & 0x1c) >> 2);
        *pix_ptr_f = ((tg & 0x03) << 6) + ((tr & 0x1f) << 1) + ta;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB4 || rgb_format == IMAGE_FORMAT_XRGB4)
    {
        unsigned char ta = p_value.x >> 4;
        unsigned char tr = p_value.x >> 4;
        unsigned char tg = p_value.y >> 4;
        unsigned char tb = p_value.z >> 4;
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_f = pix_ptr;
        unsigned char *pix_ptr_s = pix_ptr + 1;
        *pix_ptr_s = (tb << 4) + (tg);
        *pix_ptr_f = (tr << 4) + ta;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB64)
    {
        int pix_stride = 8;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        // rgb565 store in mem in little endian order
        unsigned short ta = *pix_ptr;
        unsigned short tr = *(pix_ptr + 2);
        unsigned short tg = *(pix_ptr + 4);
        unsigned short tb = *(pix_ptr + 6);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr >> 8);
        p_value.y = (tg >> 8);
        p_value.z = (tb >> 8);
        p_value.a = ta >> 8;
    }
    else if (rgb_format == IMAGE_FORMAT_ABGR64)
    {
        int pix_stride = 8;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        // rgb565 store in mem in little endian order
        unsigned short ta = *pix_ptr;
        unsigned short tb = *(pix_ptr + 2);
        unsigned short tg = *(pix_ptr + 4);
        unsigned short tr = *(pix_ptr + 6);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr >> 8);
        p_value.y = (tg >> 8);
        p_value.z = (tb >> 8);
        p_value.a = ta >> 8;
    }
    else
    {
        LOGE("not supported rgb format %d,%s", rgb_format, mapFormatToString(rgb_format).c_str());
        return -1;
    }
    return 0;
}

int getPixValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int format)
{
    if (isRGBFormat((ImgFormat)format))
    {
        getRGBValueByFormat(src, width, height, p_value, p_pos, format);
    }
    else if (isYUVFormat((ImgFormat)format))
    {
        getYUVValueByFormat(src, width, height, p_value, p_pos, format);
    }
    else if (isRAWFormat((ImgFormat)format))
    {
        getRAWValueByFormat(src, width, height, p_value, p_pos, format);
    }
    else if (isGRAYFormat((ImgFormat)format))
    {
        LOGI("this is unimplemented");
    }
    else
    {
        LOGE("unkown format");
    }

    return 0;
}
int setPixValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int format)
{
    if (isRGBFormat((ImgFormat)format))
    {
        setRGBValueByFormat(src, width, height, p_value, p_pos, format);
    }
    else if (isYUVFormat((ImgFormat)format))
    {
        setYUVValueByFormat(src, width, height, p_value, p_pos, format);
    }
    else if (isRAWFormat((ImgFormat)format))
    {
        setRAWValueByFormat(src, width, height, p_value, p_pos, format);
    }
    else if (isGRAYFormat((ImgFormat)format))
    {
        LOGI("this is unimplemented");
    }
    else
    {
        LOGE("unkown format");
    }

    return 0;
}
#if 1
// 从文件读取PPM图片
int readPPMToMem(const char *filename, unsigned char *&image, PPMHeader *header)
{
    assert(access(filename, F_OK) == 0);
    assert(image != NULL);
    assert(header != NULL);
    PPM_INFO_HEADER ppmHeader = {};
    int ret = readPPMDataFromFile(filename, image, &ppmHeader);
    header->width = ppmHeader.width;
    header->height = ppmHeader.height;
    header->type=ppmHeader.type;
    return ret;
}

// 写ppm图像到文件
int writePPMToFile(const char *filename, unsigned char *image, PPMHeader *header)
{
    assert(filename != NULL);
    assert(image != NULL);
    assert(header != NULL);
    PPM_INFO_HEADER ppmHeader = {};
    ppmHeader.width = header->width;
    ppmHeader.height = header->height;
    ppmHeader.type = header->type;
    int ret = writePPMDataToFile(filename, image, &ppmHeader);
    return ret;
}
int readBMPToMem(const char *filename, unsigned char *&image, BMPHeader *header)
{
    assert(access(filename, F_OK) == 0);
    assert(image != NULL);
    assert(header != NULL);
    unsigned int pixCnt=header->bitCount/8;
    int ret = readBmpDataFromFile(filename, header->width, header->height, pixCnt, image);
    header->imageSize = header->width * header->height * pixCnt;
    return ret;
}

// 写ppm图像到文件
#if HAS_JPEG_LIB
int writeJPGToFile(const char *filename, unsigned char *image, JPGHeader *header)
{
    assert(filename != NULL);
    assert(image != NULL);
    assert(header != NULL);
    int ret = 0;
    return ret;
}
int readJPGToMem(const char *filename, unsigned char *&image, JPGHeader *header)
{
    assert(access(filename, F_OK) == 0);
    assert(image != NULL);
    assert(header != NULL);
    int ret = 0;
    LOGI("not support jpeg decode now");
    return ret;
}
#else
int writeJPGToFile(const char *filename, unsigned char *image, JPGHeader *header)
{
    assert(filename != NULL);
    assert(image != NULL);
    assert(header != NULL);
    int ret = 0;
    int quality=header->quality;
    int width=header->width;
    int height=header->height;
    int num_components=header->bitCount/8;
    ret = tje_encode_to_file_at_quality(filename,quality,width,height,num_components,image);
    return ret;
}
int readJPGToMem(const char *filename, unsigned char *&image, JPGHeader *header)
{
    assert(access(filename, F_OK) == 0);
    assert(image != NULL);
    assert(header != NULL);
    int ret = 0;
    LOGI("not support jpeg decode now");
    return ret;
}
#endif
#if HAS_PNG_LIB
#include <png.h>
static void write_png_file(char* filename, int width, int height, png_bytep* row_pointers)
{
    FILE *fp = fopen(filename, "wb");
    if (!fp) {
        printf("Error opening file %s for writing\n", filename);
        return -1;
    }
    png_structp png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr) {
        printf("Error creating PNG write structure\n");
        fclose(fp);
        return -2;
    }
    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) {
        printf("Error creating PNG info structure\n");
        png_destroy_write_struct(&png_ptr, NULL);
        fclose(fp);
        return -3;
    }
    if (setjmp(png_jmpbuf(png_ptr))) {
        printf("Error during PNG writing\n");
        png_destroy_write_struct(&png_ptr, &info_ptr);
        fclose(fp);
        return -4;
    }
    png_init_io(png_ptr, fp);
    png_set_IHDR(png_ptr, info_ptr, width, height, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png_ptr, info_ptr);
    png_write_image(png_ptr, row_pointers);
    png_write_end(png_ptr, NULL);
    png_destroy_write_struct(&png_ptr, &info_ptr);
    fclose(fp);
    return 0;
}
int writePNGToFile(const char *filename, unsigned char *image, PNGHeader *header)
{
    assert(filename != NULL);
    assert(image != NULL);
    assert(header != NULL);
    int width = header->width;
    int height = header->height;
    int ret = 0;
   png_bytep* row_pointers = (png_bytep*)malloc(sizeof(png_bytep) * height);
    for (int y = 0; y < height; y++) {
        row_pointers[y] = (png_byte*)(image+y* width * 4);
    }
    write_png_file(filename, width, height, row_pointers);
    for (int y = 0; y < height; y++) {
        free(row_pointers[y]);
    }
    free(row_pointers);
    return ret;
}
#else
int readPNGToMem(const char *filename, unsigned char *&image, PNGHeader *header)
{
    assert(access(filename, F_OK) == 0);
    assert(image != NULL);
    assert(header != NULL);
    int ret = 0;
    return ret;
}
int writePNGToFile(const char *filename, unsigned char *image, PNGHeader *header)
{
    assert(filename != NULL);
    assert(image != NULL);
    assert(header != NULL);
    int ret = 0;
    return ret;
}
#endif
int writeBMPToFile(const char *filename, unsigned char *image, BMPHeader *header)
{
    assert(filename != NULL);
    assert(image != NULL);
    assert(header != NULL);
    int ret = writeBmpDataToFile(image, header->width, header->height, header->bitCount/8, filename);
    return ret;
}
int readTIFFToMem(const char *filename, unsigned char *&image, TIFFHeader *header)
{
    assert(access(filename, F_OK) == 0);
    assert(image != NULL);
    assert(header != NULL);
    return 0;
}
int writeTIFFToFile(const char *filename, unsigned char *image, TIFFHeader *header)
{
    assert(filename != NULL);
    assert(image != NULL);
    assert(header != NULL);
    return 0;
}
int readGIFToMem(const char *filename, unsigned char *&image, GIFHeader *header)
{
    assert(access(filename, F_OK) == 0);
    assert(image != NULL);
    assert(header != NULL);
    return 0;
}
int writeGIFToFile(const char *filename, unsigned char *image, GIFHeader *header)
{
    assert(filename != NULL);
    assert(image != NULL);
    assert(header != NULL);
    return 0;
}
#endif