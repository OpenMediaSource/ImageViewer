#include "imageutils.h"

std::map<std::string,ImgFormat> formatStringMap={
    {"PNG",IMAGE_FORMAT_PNG},
    {"JPEG",IMAGE_FORMAT_JPEG},
    {"BMP",IMAGE_FORMAT_BMP},

    //YUV series
    {"YUV",IMAGE_FORMAT_YUV},
    {"AYUV",IMAGE_FORMAT_AYUV},
    {"444P",IMAGE_FORMAT_444P},
    {"YV24",IMAGE_FORMAT_YV32},
    {"Y410",IMAGE_FORMAT_Y410},
    {"Y416",IMAGE_FORMAT_Y416},
    {"YUY2",IMAGE_FORMAT_YUY2},
    {"VYUY",IMAGE_FORMAT_VYUY},
    {"YVYU",IMAGE_FORMAT_YVYU},
    {"P208",IMAGE_FORMAT_P208},
    {"422H",IMAGE_FORMAT_422H},
    {"Y210",IMAGE_FORMAT_Y210},
    {"YV16",IMAGE_FORMAT_YV16},
    {"P010",IMAGE_FORMAT_P010},
    {"P016",IMAGE_FORMAT_P016},
    {"NV12",IMAGE_FORMAT_NV12},
    {"NV21",IMAGE_FORMAT_NV21},
    {"YV12",IMAGE_FORMAT_YV12},
    {"I420",IMAGE_FORMAT_I420},
    {"I010",IMAGE_FORMAT_I010},
    {"422V",IMAGE_FORMAT_422V},
    {"NV11",IMAGE_FORMAT_NV11},
    {"411P",IMAGE_FORMAT_411P},
    {"411R",IMAGE_FORMAT_411R},

    // RGB series
    {"RGB24",IMAGE_FORMAT_RGB24},
    {"RGBA",IMAGE_FORMAT_RGBA},
    {"BGRA",IMAGE_FORMAT_BGRA},
    {"ARGB",IMAGE_FORMAT_ARGB},
    {"ABGR",IMAGE_FORMAT_ABGR},
    {"RGBX",IMAGE_FORMAT_RGBX},
    {"BGRX",IMAGE_FORMAT_BGRX},
    {"XRGB",IMAGE_FORMAT_XRGB},
    {"RGBP",IMAGE_FORMAT_RGBP},
    {"BGRP",IMAGE_FORMAT_BGRP},
    {"BGR565",IMAGE_FORMAT_BGR565},
    {"RGB565",IMAGE_FORMAT_RGB565},
    {"ARGB64",IMAGE_FORMAT_ARGB64},
    {"ABGR64",IMAGE_FORMAT_ABGR64},
    {"AR30",IMAGE_FORMAT_AR30},
    {"AB30",IMAGE_FORMAT_AB30},
    //gray series
    {"Y16",IMAGE_FORMAT_Y16},
    {"Y8",IMAGE_FORMAT_Y8},
    {"Y800",IMAGE_FORMAT_Y800}
};
static ImgInfo formatDesc[]={
    {"PNG",IMAGE_FORMAT_PNG,-1},
    {"JPEG",IMAGE_FORMAT_JPEG,-1},
    {"BMP",IMAGE_FORMAT_BMP,-1},

    //YUV series
    {"YUV",IMAGE_FORMAT_YUV,3},
    {"AYUV",IMAGE_FORMAT_AYUV,4},
    {"444P",IMAGE_FORMAT_444P,3},
    {"YV24",IMAGE_FORMAT_YV32,4},
    {"Y410",IMAGE_FORMAT_Y410,4},
    {"Y416",IMAGE_FORMAT_Y416,8},
    {"YUY2",IMAGE_FORMAT_YUY2,2},
    {"YUYV",IMAGE_FORMAT_YUY2,2},
    {"VYUY",IMAGE_FORMAT_VYUY,2},
    {"YVYU",IMAGE_FORMAT_YVYU,2},
    {"P208",IMAGE_FORMAT_P208,2},
    {"422H",IMAGE_FORMAT_422H,2},
    {"Y210",IMAGE_FORMAT_Y210,4},
    {"YV16",IMAGE_FORMAT_YV16,4},
    {"P010",IMAGE_FORMAT_P010,4},
    {"P016",IMAGE_FORMAT_P016,4},
    {"NV12",IMAGE_FORMAT_NV12,1.5},
    {"NV21",IMAGE_FORMAT_NV21,1.5},
    {"YV12(IMC3)",IMAGE_FORMAT_YV12,1.5},
    {"I420(IYUV)",IMAGE_FORMAT_I420,1.5},
    {"I010",IMAGE_FORMAT_I010,3},
    {"422V",IMAGE_FORMAT_422V,2},
    {"NV11",IMAGE_FORMAT_NV11,1.5},
    {"411P",IMAGE_FORMAT_411P,1.5},
    {"411R",IMAGE_FORMAT_411R,1.5},

    // RGB series
    {"RGB24",IMAGE_FORMAT_RGB24,3},
    {"RGBA",IMAGE_FORMAT_RGBA,4},
    {"BGRA",IMAGE_FORMAT_BGRA,4},
    {"ARGB",IMAGE_FORMAT_ARGB,4},
    {"ABGR",IMAGE_FORMAT_ABGR,4},
    {"RGBX",IMAGE_FORMAT_RGBX,4},
    {"BGRX",IMAGE_FORMAT_BGRX,4},
    {"XRGB",IMAGE_FORMAT_XRGB,4},
    {"RGBP",IMAGE_FORMAT_RGBP,3},
    {"BGRP",IMAGE_FORMAT_BGRP,3},
    {"BGR565",IMAGE_FORMAT_BGR565,2},
    {"RGB565",IMAGE_FORMAT_RGB565,2},
    {"ARGB64",IMAGE_FORMAT_ARGB64,8},
    {"ABGR64",IMAGE_FORMAT_ABGR64,8},
    {"AR30",IMAGE_FORMAT_AR30,4},
    {"AB30",IMAGE_FORMAT_AB30,4},
    //gray series
    {"Y16",IMAGE_FORMAT_Y16,2},
    {"Y8",IMAGE_FORMAT_Y8,1},
    {"Y800",IMAGE_FORMAT_Y800,1}
};
int mapStringToFormat(string value)
{
    std::map<std::string,ImgFormat>::iterator it;
    for(it=formatStringMap.begin();it!=formatStringMap.end();it++)
    {
        if(!strcasecmp(it->first.c_str(),value.c_str()))
        {
            return it->second;
        }
    }
    return -1;
}
string mapFormatToString(int value)
{
    std::map<std::string,ImgFormat>::iterator it;
    for(it=formatStringMap.begin();it!=formatStringMap.end();it++)
    {
        if(it->second==(ImgFormat)value)
        {
            return it->first;
        }
    }
    return "";
}
unsigned int getImageBitsPerPix(int format)
{
    unsigned int bitsPerPix=0;
    switch(format)
    {
        // YUV444 series
    case IMAGE_FORMAT_YUV:
    case IMAGE_FORMAT_444P:
    case IMAGE_FORMAT_YV24:
        bitsPerPix=24;
        break;
    case IMAGE_FORMAT_AYUV:
    case IMAGE_FORMAT_YV32:
    case IMAGE_FORMAT_Y410:
        bitsPerPix=32;
        break;
    case IMAGE_FORMAT_Y416:
        bitsPerPix=64;
        break;
    case  IMAGE_FORMAT_YUY2:
    case  IMAGE_FORMAT_VYUY:
    case  IMAGE_FORMAT_YVYU:
    case  IMAGE_FORMAT_P208:
    case  IMAGE_FORMAT_422H:
    case  IMAGE_FORMAT_Y210:
    case  IMAGE_FORMAT_YV16:
        bitsPerPix=16;
        break;
    case  IMAGE_FORMAT_Y216:
    case  IMAGE_FORMAT_P010:
    case  IMAGE_FORMAT_P016:
        bitsPerPix=64;
        break;
    case IMAGE_FORMAT_NV12:
    case IMAGE_FORMAT_NV21:
    case IMAGE_FORMAT_YV12:
    case IMAGE_FORMAT_I420:
        bitsPerPix=12;
        break;
    case IMAGE_FORMAT_I010:
        bitsPerPix=24;
        break;
    case IMAGE_FORMAT_422V:
        bitsPerPix=16;
        break;
    case IMAGE_FORMAT_NV11:
    case IMAGE_FORMAT_411P:
    case IMAGE_FORMAT_411R:
        bitsPerPix=12;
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
        bitsPerPix=32;
        break;
    case IMAGE_FORMAT_RGBP:
    case IMAGE_FORMAT_BGRP:
        bitsPerPix=24;
        break;
    case IMAGE_FORMAT_BGR565:
    case IMAGE_FORMAT_RGB565:
        bitsPerPix=16;
        break;
    case IMAGE_FORMAT_ARGB64:
    case IMAGE_FORMAT_ABGR64:
        bitsPerPix=64;
        break;
    case IMAGE_FORMAT_Y8:
    case IMAGE_FORMAT_Y800:
        bitsPerPix=8;
        break;
    case IMAGE_FORMAT_Y16:
        bitsPerPix=16;
        break;
    case IMAGE_FORMAT_AI44:
        bitsPerPix=8;
        break;
    default:
        LOGI("unkown format \n");
        break;
    }
    return bitsPerPix;
}
unsigned int caculateImageSize(unsigned int width,unsigned int height,int format)
{
    unsigned int size=0;
    unsigned int bitsPerPix=getImageBitsPerPix(format);
    size=width*height*bitsPerPix;
    if(size%8)
    {
        LOGI(" unsupport image size");
        return -1;
    }
    return size/8;
}
int readFileToMem(const char* filename,int size,unsigned char *image)
{
    if(image==nullptr)
    {
        LOGI("image ptr is null \n");
        return -1;
    }

    if(access(filename,F_OK))
    {
        LOGE("file %s not exsist\n", filename);
        return -1;
    }
    FILE *fd = fopen(filename, "rb");
    if (fd == NULL)
    {
        LOGE("open failed!");
        exit(1);
    }
    size_t read_size=fread(image, size, 1, fd);
    if ( read_size< 0)
    {
        LOGI("read file %s failed\n", filename);
        return -2;
    }
    fclose(fd);
    return 0;
}
int readMemToFile(const char* filename,int size,unsigned char *image)
{
    if(image==nullptr)
    {
        LOGE("image ptr is null \n");
        return -1;
    }
    FILE *fd = fopen(filename, "wb");
    if (fd == NULL)
    {
        LOGE("open failed!");
        exit(1);
    }
    size_t write_size=fwrite(image, size, 1, fd);
    if ( write_size< 0)
    {
        LOGE("write file %s failed\n", filename);
        return -2;
    }
    fclose(fd);
    return 0;
}

unsigned long getCurrentTime()
{
    struct timeval tv;
    gettimeofday(&tv,NULL);
    return tv.tv_sec*1000000+tv.tv_usec;
}
