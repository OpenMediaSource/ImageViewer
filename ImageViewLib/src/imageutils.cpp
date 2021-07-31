#include "imageutils.h"

ImageUtils::ImageUtils()
{
    log=std::make_shared<Log>(new Log(typeid(*this).name()));
}
unsigned int ImageUtils::CaculateImageSize(unsigned int width,unsigned int height,ImgFormat format)
{
    unsigned int size=0;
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
        log->warning("class : ",typeid(*this).name(),","," unsupport image format");
        break;
    }
    if(size%8)
    {
        log->warning("class : ",typeid(*this).name(),","," unsupport image size");
        return -1;
    }
    size=width*height*bitsPerPix;
    return size/8;
}
