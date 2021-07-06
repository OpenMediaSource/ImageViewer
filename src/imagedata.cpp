#include "imagedata.h"

ImageData::ImageData(QString image,QImgFmt format,QSize size)
{
    file=image;
    imageSize=size;
    imageFormat=format;
    memset(&sizePerPixes,0,sizeof(sizePerPixes));
    QFile file(image);
    file.open(QIODevice::ReadOnly);
    dataByte=file.readAll();
    file.close();
}
void ImageData::ImageData::readComponentData()
{

}

void ImageData::getImageMemInfo()
{
    int i=0;
    switch (imageFormat) {
    case IMAGE_FORMAT_YUV:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=3;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=-1;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_AYUV:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=4;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=3;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        break;
    case IMAGE_FORMAT_RGBA:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=4;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=3;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        break;
    case IMAGE_FORMAT_BGRA:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=4;
        offset[i]=2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=3;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        break;
    case IMAGE_FORMAT_ABGR:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=4;
        offset[i]=3;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        break;
    case IMAGE_FORMAT_ARGB:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=4;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=3;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        break;
    case IMAGE_FORMAT_RGBX:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=4;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        break;
    case IMAGE_FORMAT_BGRX:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=4;
        offset[i]=2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        break;
    case IMAGE_FORMAT_XRGB:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=4;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=3;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        break;
    case IMAGE_FORMAT_BGR565:
        memFormat=MEM_FMT_PACKET;
        unitFlag=1;
        sizePerPixes.bitsPerPixes=16;
        offset[i]=12;
        sizePerPixes.usedSize[i]=5;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=6;
        sizePerPixes.usedSize[i]=6;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=0;
        sizePerPixes.usedSize[i]=5;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_RGB565:
        memFormat=MEM_FMT_PACKET;
        unitFlag=1;
        sizePerPixes.bitsPerPixes=16;
        offset[i]=0;
        sizePerPixes.usedSize[i]=5;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=6;
        sizePerPixes.usedSize[i]=6;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=12;
        sizePerPixes.usedSize[i]=5;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_YUY2:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=2;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=1;
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=3;
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_VYUY:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=2;
        offset[i]=1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=2;
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=0;
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_YVYU:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=2;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=3;
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=1;
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_Y410:
        memFormat=MEM_FMT_PACKET;
        unitFlag=1;
        sizePerPixes.bitsPerPixes=32;
        offset[i]=10;
        sizePerPixes.usedSize[i]=10;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=0;
        sizePerPixes.usedSize[i]=10;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=20;
        sizePerPixes.usedSize[i]=10;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=30;
        sizePerPixes.usedSize[i]=2;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        break;
    case IMAGE_FORMAT_Y416:
        memFormat=MEM_FMT_PACKET;
        unitFlag=1;
        sizePerPixes.bitsPerPixes=64;
        offset[i]=32;
        sizePerPixes.usedSize[i]=16;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=48;
        sizePerPixes.usedSize[i]=16;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=16;
        sizePerPixes.usedSize[i]=16;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=0;
        sizePerPixes.usedSize[i]=16;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        break;
    case IMAGE_FORMAT_Y210:
        memFormat=MEM_FMT_PACKET;
        unitFlag=1;
        sizePerPixes.bitsPerPixes=64;
        offset[i]=0;
        sizePerPixes.usedSize[i]=16;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=16;
        sizePerPixes.usedSize[i]=16;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=32;
        sizePerPixes.usedSize[i]=16;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=48;
        sizePerPixes.usedSize[i]=16;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        break;
    case IMAGE_FORMAT_Y216:
        memFormat=MEM_FMT_PACKET;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=8;
        offset[i]=0;
        sizePerPixes.usedSize[i]=2;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=2;
        sizePerPixes.usedSize[i]=2;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=4;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width()*sizePerPixes.bytesPerPixes;
        break;
    case  IMAGE_FORMAT_Y16:
        memFormat=MEM_FMT_PACKET;
        unitFlag=1;
        sizePerPixes.bitsPerPixes=16;
        offset[i]=0;
        sizePerPixes.usedSize[i]=16;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_Y800:
    case IMAGE_FORMAT_Y8:
        memFormat=MEM_FMT_PACKET;
        unitFlag=1;
        sizePerPixes.bitsPerPixes=8;
        offset[i]=0;
        sizePerPixes.usedSize[i]=8;
        stride[i++]=imageSize.width()*sizePerPixes.bitsPerPixes;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_444P:
        memFormat=MEM_FMT_PLANE;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=3;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=offset[i-1]+imageSize.width()*imageSize.height();
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=offset[i-1]+imageSize.width()*imageSize.height();
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_YV24:
        memFormat=MEM_FMT_PLANE;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=3;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height()*2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height();
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
    case IMAGE_FORMAT_YV32:
        memFormat=MEM_FMT_PLANE;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=4;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height()*2;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height();
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height()*3;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        break;
    case IMAGE_FORMAT_P208:
        memFormat=MEM_FMT_PLANE;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=2;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height();
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height()+1;
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width();
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_422H:
        memFormat=MEM_FMT_PLANE;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=2;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height();
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*0.5;
        offset[i]=imageSize.width()*imageSize.height()*1.5;
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*0.5;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_YV16:
        memFormat=MEM_FMT_PLANE;
        unitFlag=0;
        sizePerPixes.bytesPerPixes=2;
        offset[i]=0;
        sizePerPixes.usedSize[i]=1;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height()*1.5;
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*0.5;
        offset[i]=imageSize.width()*imageSize.height();
        sizePerPixes.usedSize[i]=0.5;
        stride[i++]=imageSize.width()*0.5;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_P010:
        memFormat=MEM_FMT_PLANE;
        unitFlag=1;
        sizePerPixes.bytesPerPixes=24;
        offset[i]=0;
        sizePerPixes.usedSize[i]=10;
        sizePerPixes.occupiedSize[i]=16;
        stride[i++]=imageSize.width()*2;
        offset[i]=imageSize.width()*imageSize.height()*2;
        sizePerPixes.usedSize[i]=2.5;
        sizePerPixes.occupiedSize[i]=4;
        stride[i++]=imageSize.width();
        offset[i]=imageSize.width()*imageSize.height();
        sizePerPixes.usedSize[i]=2.5;
        sizePerPixes.occupiedSize[i]=4;
        stride[i++]=imageSize.width()*0.5;
        offset[i]=-1;
        sizePerPixes.usedSize[i]=0;
        stride[i++]=-1;
        break;
    case IMAGE_FORMAT_P016:
    case IMAGE_FORMAT_NV12:
    case IMAGE_FORMAT_NV21:
    case IMAGE_FORMAT_YV12:
    case IMAGE_FORMAT_I420:
    case IMAGE_FORMAT_I010:
    case IMAGE_FORMAT_422V:
    case IMAGE_FORMAT_NV11:
    case IMAGE_FORMAT_411P:
    case IMAGE_FORMAT_411R:
    case IMAGE_FORMAT_RGBP:
    case IMAGE_FORMAT_BGRP:
    case IMAGE_FORMAT_ARGB64:
    case IMAGE_FORMAT_ABGR64:
    case IMAGE_FORMAT_AR30:
    case IMAGE_FORMAT_AB30:
        memFormat=MEM_FMT_PLANE;
        break;
    default:
        break;
    }
}
//read YUV444 data
void ImageData::readDataFromYUV(){
    int bytesPerPixes=3;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            //extract Y data
            componentData[0][i*imageSize.width()+j]=dataByte[i*imageSize.width()*bytesPerPixes*j];
            //extract U data
            componentData[1][i*imageSize.width()+j]=dataByte[i*imageSize.width()*bytesPerPixes*j+1];
            //extract V data
            componentData[2][i*imageSize.width()+j]=dataByte[i*imageSize.width()*bytesPerPixes*j+2];
            //extract A data,default 0xff while no A component
            componentData[0][i*imageSize.width()+j]=0xff;
        }
}
void ImageData::readDataFromAYUV(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            //extract Y data
            componentData[0][i*imageSize.width()+j]=dataByte[i*imageSize.width()*bytesPerPixes*j+1];
            //extract U data
            componentData[1][i*imageSize.width()+j]=dataByte[i*imageSize.width()*bytesPerPixes*j+2];
            //extract V data
            componentData[2][i*imageSize.width()+j]=dataByte[i*imageSize.width()*bytesPerPixes*j+3];
            //extract A data
            componentData[2][i*imageSize.width()+j]=dataByte[i*imageSize.width()*bytesPerPixes*j];
        }
}
void ImageData::readDataFrom444P(){
    char* Ypointer=dataByte.data();
    char* Upointer=Ypointer+imageSize.width()*imageSize.height();
    char* Vpointer=Upointer+imageSize.width()*imageSize.height();
    memcpy(componentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    memcpy(componentData[1].data(),Upointer,imageSize.width()*imageSize.height());
    memcpy(componentData[2].data(),Vpointer,imageSize.width()*imageSize.height());
    memset(componentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromYV24(){}
void ImageData::readDataFromYV32(){}
void ImageData::readDataFromY410(){}
void ImageData::readDataFromY416(){}

//read YUV422 data
void ImageData::readDataFromYUV2(){}
void ImageData::readDataFromVYUY(){}
void ImageData::readDataFromYVYU(){}
void ImageData:: readDataFromP208(){}
void ImageData::readDataFrom422H(){}
void ImageData::readDataFromY210(){}
void ImageData::readDataFromY216(){}
void ImageData::readDataFromYV16(){}
void ImageData::readDataFromP010(){}
void ImageData::readDataFromP016(){}

//read YUV420 data
void ImageData::readDataFromNV12(){}
void ImageData::readDataFromNV21(){}
void ImageData::readDataFromYV12(){}
void ImageData::readDataFromI410(){}
void ImageData::readDataFromI010(){}

//read YUV440 data
void ImageData::readDataFrom422V(){}

//read YUV440 data
void ImageData::readDataFromNV11(){}
void ImageData::readDataFrom411P(){}
void ImageData::readDataFrom411R(){}

//read RGB data
void ImageData::readDataFromRGBA(){}
void ImageData::readDataFromBGRA(){}
void ImageData::readDataFromARGB(){}
void ImageData::readDataFromABGR(){}
void ImageData::readDataFromRGBX(){}
void ImageData::readDataFromBGRX(){}
void ImageData::readDataFromXRGB(){}
void ImageData::readDataFromRGBP(){}
void ImageData::readDataFromBGRP(){}
void ImageData::readDataFromRGB565(){}
void ImageData::readDataFromBGR565(){}
void ImageData::readDataFromARGB64(){}
void ImageData::readDataFromABGR64(){}
void ImageData::readDataFromAR30(){}
void ImageData::readDataFromAB30(){}

//read GRAY data
void ImageData::readDataFromY16(){}
void ImageData::readDataFromY8(){}
void ImageData::readDataFromY800(){}

