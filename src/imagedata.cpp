#include "imagedata.h"

ImageData::ImageData(QString image,QImgFmt format,QSize size)
{
    file=image;
    imageSize=size;
    imageFormat=format;
    QFile file(image);
    file.open(QIODevice::ReadOnly);
    dataByte=file.readAll();
    file.close();
}
void ImageData::readComponentData()
{

}
enum QImgFmt{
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
    IMAGE_FORMAT_RGBP,
    IMAGE_FORMAT_BGRP,
    IMAGE_FORMAT_BGR565,
    IMAGE_FORMAT_RGB565,
    IMAGE_FORMAT_ARGB64,
    IMAGE_FORMAT_ABGR64,
    IMAGE_FORMAT_AR30,
    IMAGE_FORMAT_AB30,
    IMAGE_FORMAT_MAX
};
void ImageData::getImageMemFormat()
{
    switch (imageFormat) {
    case IMAGE_FORMAT_YUV:
    case IMAGE_FORMAT_AYUV:
        break;
    case IMAGE_FORMAT_444P:
        break;
    case IMAGE_FORMAT_YV24:
        break;
    case IMAGE_FORMAT_YV32:
        break;
    case IMAGE_FORMAT_Y410:
        break;
    case IMAGE_FORMAT_Y416:
        break;
    case IMAGE_FORMAT_YUY2:
        break;
    case IMAGE_FORMAT_VYUY:
        break;
    case IMAGE_FORMAT_YVYU:
        break;
    case IMAGE_FORMAT_P208:
        break;
    case IMAGE_FORMAT_422H:
        break;
    case IMAGE_FORMAT_Y210:
        break;
    case IMAGE_FORMAT_Y216:
        break;
    case IMAGE_FORMAT_YV16:
        break;
    case IMAGE_FORMAT_P010:
        break;
    case IMAGE_FORMAT_P016:
        break;
    case IMAGE_FORMAT_NV12:
        break;
    case IMAGE_FORMAT_NV21:
        break;
    case IMAGE_FORMAT_YV12:
        break;
    case IMAGE_FORMAT_I420:
        break;
    case IMAGE_FORMAT_I010:
        break;
    case IMAGE_FORMAT_422V:
        break;
    case IMAGE_FORMAT_NV11:
        break;
    case IMAGE_FORMAT_411P:
        break;
    case IMAGE_FORMAT_411R:
        break;
    case IMAGE_FORMAT_RGBA:
        break;
    case IMAGE_FORMAT_BGRA:
        break;
    case IMAGE_FORMAT_ABGR:
        break;
    case IMAGE_FORMAT_ARGB:
        break;
    case IMAGE_FORMAT_RGBX:
        break;
    case IMAGE_FORMAT_BGRX:
        break;
    case IMAGE_FORMAT_XRGB:
        break;
    case IMAGE_FORMAT_RGBP:
        break;
    case IMAGE_FORMAT_BGRP:
        break;
    case IMAGE_FORMAT_BGR565:
        break;
    case IMAGE_FORMAT_RGB565:
        break;
    case IMAGE_FORMAT_ARGB64:
        break;
    case IMAGE_FORMAT_ABGR64:
        break;
    case IMAGE_FORMAT_AR30:
        break;
    case IMAGE_FORMAT_AB30:
        break;
    default:
        break;
    }
}
