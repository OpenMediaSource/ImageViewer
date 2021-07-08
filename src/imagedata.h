#ifndef IMAGEDATA_H
#define IMAGEDATA_H
#include <QSharedPointer>
#include <QByteArray>
#include <QFile>
#include <QSize>
#include <QDataStream>
#include <QFileInfo>
#include <qmath.h>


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
    //gray series
    IMAGE_FORMAT_Y16,
    IMAGE_FORMAT_Y8,
    IMAGE_FORMAT_Y800,
    IMAGE_FORMAT_MAX
};
enum MemFormat
{
    MEM_FMT_PLANE,
    MEM_FMT_PACKET
};
enum PixFormat
{
    PIX_FMT_444,
    PIX_FMT_422,
    PIX_FMT_420,
    PIX_FMT_411,
    PIX_FMT_440,

};
#define COMPONENT_NUM 4
class ImageData
{
public:
    ImageData(QString image,QImgFmt format,QSize size);
    ~ImageData(){};
    // image base info
    QString file;
    QByteArray dataByte;
    QImgFmt imageFormat;
    QSize imageSize;
    //image mem layout info
    MemFormat memFormat;
    //Y,U,V,A or R,G,B,A order in offset or stride array
    // and its units is bits or bytes accorfing to unitsFlag
    //0 for bytes and 1 for bits
    int unitFlag;
    int offset[COMPONENT_NUM];
    int stride[COMPONENT_NUM];
    union
    {
        //mem bytes per pixes, maybe 3,2 or 1.5
        float bytesPerPixes;
        int bitsPerPixes;
        //used real size for component Y,U,V or R,G,B
        float usedSize[COMPONENT_NUM];
        float occupiedSize[COMPONENT_NUM];
    }sizePerPixes;
    //YUVA component data
    QByteArray YUVAcomponentData[COMPONENT_NUM];
    QByteArray RGBAcomponentData[COMPONENT_NUM];

private:
    void readComponentData();
    void getImageMemInfo();
    void getImageMemFormat();
    void getImageMemStride();
    void getImageMemOffset();

    //read YUV444 data
    void readDataFromYUV();
    void readDataFromAYUV();
    void readDataFrom444P();
    void readDataFromYV24();
    void readDataFromYV32();
    void readDataFromY410();
    void readDataFromY416();

    //read YUV422 data
    void readDataFromYUV2();
    void readDataFromVYUY();
    void readDataFromYVYU();
    void readDataFromP208();
    void readDataFrom422H();
    void readDataFromY210();
    void readDataFromY216();
    void readDataFromYV16();
    void readDataFromP010();
    void readDataFromP016();

    //read YUV420 data
    void readDataFromNV12();
    void readDataFromNV21();
    void readDataFromYV12();
    void readDataFromI420();
    void readDataFromI010();

    //read YUV440 data
    void readDataFrom422V();

    //read YUV440 data
    void readDataFromNV11();
    void readDataFrom411P();
    void readDataFrom411R();

    //read RGB data
    void readDataFromRGBA();
    void readDataFromBGRA();
    void readDataFromARGB();
    void readDataFromABGR();
    void readDataFromRGBX();
    void readDataFromBGRX();
    void readDataFromXRGB();
    void readDataFromRGBP();
    void readDataFromBGRP();
    void readDataFromRGB565();
    void readDataFromBGR565();
    void readDataFromARGB64();
    void readDataFromABGR64();
    void readDataFromAR30();
    void readDataFromAB30();

   //read GRAY data
    void readDataFromY16();
    void readDataFromY8();
    void readDataFromY800();

};
class YUVData:public ImageData
{
public:
    ImageData YUVdata;
};
class RGBData:public ImageData
{
public:
    ImageData RGBdata;
};

#endif // IMAGEDATA_H
