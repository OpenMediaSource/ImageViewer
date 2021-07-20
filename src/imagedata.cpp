#include "imagedata.h"

ImageData::ImageData(QString image,QImgFmt format,QSize size)
{
    qDebug("yuv file path %s ",qUtf8Printable(image));
    qDebug("yuv file size (%d,%d) ",size.width(),size.height());
    qDebug("yuv file format %d ",format);
    file=image;
    imageSize=size;
    imageFormat=format;
    QFile file(image);
    file.open(QIODevice::ReadOnly);
    dataByte=file.readAll();
    file.close();
}
int ImageData::width()
{
    return imageSize.width();
}
int ImageData::height()
{
    return imageSize.height();
}

char* ImageData::data()
{
    if(imageFormat>=IMAGE_FORMAT_YUV&&imageFormat<=IMAGE_FORMAT_411R)
    {
        readYUVAcomponentData();
        for(int i=0;i<imageSize.width();i++)
            for(int j=0;j<imageSize.height();j++)
            {
                int index=i*imageSize.width()+j;
                char Y=YUVAcomponentData[0][index];
                char U=YUVAcomponentData[1][index];
                char V=YUVAcomponentData[2][index];
                char A=YUVAcomponentData[3][index];
                // YUVA to RGBA
#if 1
                char R = Y+1.4075 *(V-128);
                char G = Y-0.3455 *(U-128)-0.7169*(V-128);
                char B = Y+1.779 *(U-128);
#endif

                RGBAData->append(R);
                RGBAData->append(G);
                RGBAData->append(B);
                RGBAData->append(A);
            }
    }
    else if(imageFormat>=IMAGE_FORMAT_RGBA&&imageFormat<=IMAGE_FORMAT_AB30)
    {
        readRGBAcomponentData();
        for(int i=0;i<imageSize.width();i++)
            for(int j=0;j<imageSize.height();j++)
            {
                int index=i*imageSize.width()+j;
                RGBAData->append(RGBAcomponentData[0][index]);
                RGBAData->append(RGBAcomponentData[1][index]);
                RGBAData->append(RGBAcomponentData[2][index]);
                RGBAData->append(RGBAcomponentData[3][index]);
            }
    }
    else if(imageFormat>=IMAGE_FORMAT_Y16&&imageFormat<=IMAGE_FORMAT_Y800)
    {
        readYUVAcomponentData();
        for(int i=0;i<imageSize.width();i++)
            for(int j=0;j<imageSize.height();j++)
            {
                int index=i*imageSize.width()+j;
                char Y=YUVAcomponentData[0][index];
                char U=0;
                char V=0;
                char A=YUVAcomponentData[3][index];
                // YUVA to RGBA
                char R = Y;
                char G = U;
                char B = V;
                RGBAData->append(R);
                RGBAData->append(G);
                RGBAData->append(B);
                RGBAData->append(A);
            }
    }
    return RGBAData->data();
}

void ImageData::ImageData::readRGBAcomponentData()
{
    switch (imageFormat) {
    case IMAGE_FORMAT_RGBA:
        readDataFromRGBA();
        break;
    case IMAGE_FORMAT_BGRA:
        readDataFromBGRA();
        break;
    case IMAGE_FORMAT_ABGR:
        readDataFromABGR();
        break;
    case IMAGE_FORMAT_ARGB:
        readDataFromARGB();
        break;
    case IMAGE_FORMAT_RGBX:
        readDataFromRGBX();
        break;
    case IMAGE_FORMAT_BGRX:
        readDataFromBGRX();
        break;
    case IMAGE_FORMAT_XRGB:
        readDataFromXRGB();
        break;
    case IMAGE_FORMAT_BGR565:
        readDataFromBGR565();
        break;
    case IMAGE_FORMAT_RGB565:
        readDataFromRGB565();
        break;
    case IMAGE_FORMAT_RGBP:
        readDataFromRGBP();
        break;
    case IMAGE_FORMAT_BGRP:
        readDataFromBGRP();
        break;
    case IMAGE_FORMAT_ARGB64:
        readDataFromARGB64();
        break;
    case IMAGE_FORMAT_ABGR64:
        readDataFromABGR64();
        break;
    case IMAGE_FORMAT_AR30:
        readDataFromAR30();
        break;
    case IMAGE_FORMAT_AB30:
        readDataFromAB30();
        break;
    default:
        break;
    }
    qDebug("read RGBA data finished");
    qDebug("read R data size %d",RGBAcomponentData[0].size());
    qDebug("read G data size %d",RGBAcomponentData[1].size());
    qDebug("read B data size %d",RGBAcomponentData[2].size());
    qDebug("read A data size %d",RGBAcomponentData[3].size());
}
void ImageData::ImageData::readYUVAcomponentData()
{
    switch (imageFormat) {
    case IMAGE_FORMAT_YUV:
        readDataFromYUV();
        break;
    case IMAGE_FORMAT_AYUV:
        readDataFromAYUV();
        break;
    case IMAGE_FORMAT_YUY2:
        readDataFromYUY2();
        break;
    case IMAGE_FORMAT_VYUY:
        readDataFromVYUY();
        break;
    case IMAGE_FORMAT_YVYU:
        readDataFromYVYU();
        break;
    case IMAGE_FORMAT_Y410:
        readDataFromY410();
        break;
    case IMAGE_FORMAT_Y416:
        readDataFromY416();
        break;
    case IMAGE_FORMAT_Y210:
        readDataFromY210();
        break;
    case IMAGE_FORMAT_Y216:
        readDataFromY216();
        break;
    case  IMAGE_FORMAT_Y16:
        readDataFromY16();
        break;
    case IMAGE_FORMAT_Y800:
        readDataFromY800();
        break;
    case IMAGE_FORMAT_Y8:
        readDataFromY8();
        break;
    case IMAGE_FORMAT_444P:
        readDataFrom444P();
        break;
    case IMAGE_FORMAT_YV24:
        readDataFromYV24();
        break;
    case IMAGE_FORMAT_YV32:
        readDataFromYV32();
        break;
    case IMAGE_FORMAT_P208:
        readDataFromP208();
        break;
    case IMAGE_FORMAT_422H:
        readDataFrom422H();
        break;
    case IMAGE_FORMAT_YV16:
        readDataFromYV16();
        break;
    case IMAGE_FORMAT_P010:
        readDataFromP010();
        break;
    case IMAGE_FORMAT_P016:
        readDataFromP016();
        break;
    case IMAGE_FORMAT_NV12:
        readDataFromNV12();
        break;
    case IMAGE_FORMAT_NV21:
        readDataFromNV21();
        break;
    case IMAGE_FORMAT_YV12:
        readDataFromYV12();
        break;
    case IMAGE_FORMAT_I420:
        readDataFromI420();
        break;
    case IMAGE_FORMAT_I010:
        readDataFromI010();
        break;
    case IMAGE_FORMAT_422V:
        readDataFrom422V();
        break;
    case IMAGE_FORMAT_NV11:
        readDataFromNV11();
        break;
    case IMAGE_FORMAT_411P:
        readDataFrom411P();
        break;
    case IMAGE_FORMAT_411R:
        readDataFrom411R();
        break;
    default:
        break;
    }
    qDebug("read YUVA data finished");
    qDebug("read Y data size %d",YUVAcomponentData[0].size());
    qDebug("read U data size %d",YUVAcomponentData[1].size());
    qDebug("read V data size %d",YUVAcomponentData[2].size());
    qDebug("read A data size %d",YUVAcomponentData[3].size());
}

//read YUV444 data
void ImageData::readDataFromYUV(){
    int bytesPerPixes=3;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            //extract Y data
            YUVAcomponentData[0].append(dataByte[i*imageSize.width()*bytesPerPixes*j]);
            //extract U data
            YUVAcomponentData[1].append(dataByte[i*imageSize.width()*bytesPerPixes*j+1]);
            //extract V data
            YUVAcomponentData[2].append(dataByte[i*imageSize.width()*bytesPerPixes*j+2]);
            //extract A data,default 0xff while no A component
            YUVAcomponentData[0].append(0xff);
        }
}
void ImageData::readDataFromAYUV(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            //extract Y data
            YUVAcomponentData[0].append(dataByte[i*imageSize.width()*bytesPerPixes*j+1]);
            //extract U data
            YUVAcomponentData[1].append(dataByte[i*imageSize.width()*bytesPerPixes*j+2]);
            //extract V data
            YUVAcomponentData[2].append(dataByte[i*imageSize.width()*bytesPerPixes*j+3]);
            //extract A data
            YUVAcomponentData[2].append(dataByte[i*imageSize.width()*bytesPerPixes*j]);
        }
}
void ImageData::readDataFrom444P(){
    char* Ypointer=dataByte.data();
    char* Upointer=Ypointer+imageSize.width()*imageSize.height();
    char* Vpointer=Upointer+imageSize.width()*imageSize.height();
    YUVAcomponentData[0].reserve(imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    YUVAcomponentData[1].reserve(imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height());
    YUVAcomponentData[2].reserve(imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height());
    YUVAcomponentData[3].reserve(imageSize.width()*imageSize.height());
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromYV24(){
    char* Ypointer=dataByte.data();
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height();
    char* Upointer=Vpointer+imageSize.width()*imageSize.height();
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height());
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromYV32(){
    char* Ypointer=dataByte.data();
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height();
    char* Upointer=Vpointer+imageSize.width()*imageSize.height();
    char* Apointer=Vpointer+imageSize.width()*imageSize.height();

    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[2].data(),Apointer,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromY410(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            unsigned int value=dataByte[i*imageSize.width()*bytesPerPixes*j];
            value+=dataByte[i*imageSize.width()*bytesPerPixes*j+1]<<8;
            value+=dataByte[i*imageSize.width()*bytesPerPixes*j+2]<<16;
            value+=dataByte[i*imageSize.width()*bytesPerPixes*j+3]<<24;
            //extract Y data
            char Y=value & (0x3ff<<10);
            YUVAcomponentData[0].append(Y);
            //extract U data
            char U=value & (0x3ff);
            YUVAcomponentData[1].append(U);
            //extract V data
            char V=value & (0x3ff<<20);
            YUVAcomponentData[2].append(V);
            //extract A data
            char A=value & (0x3<<30);
            YUVAcomponentData[2].append(A);
        }
}
void ImageData::readDataFromY416(){
    int bytesPerPixes=8;
    int shortValueMax=(qPow(2,16)-1);
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            char A =(dataByte[i*imageSize.width()*bytesPerPixes*j]+(dataByte[i*imageSize.width()*bytesPerPixes*j+1]<<8))/ shortValueMax* 255;
            char V =(dataByte[i*imageSize.width()*bytesPerPixes*j+2]+(dataByte[i*imageSize.width()*bytesPerPixes*j+3]<<8))/shortValueMax * 255;
            char Y =(dataByte[i*imageSize.width()*bytesPerPixes*j+4]+(dataByte[i*imageSize.width()*bytesPerPixes*j+5]<<8))/shortValueMax * 255;
            char U =(dataByte[i*imageSize.width()*bytesPerPixes*j+6]+(dataByte[i*imageSize.width()*bytesPerPixes*j+7]<<8))/shortValueMax * 255;
            //extract Y data
            YUVAcomponentData[0].append(Y);
            //extract U data
            YUVAcomponentData[1].append(U);
            //extract V data
            YUVAcomponentData[2].append(V);
            //extract A data
            YUVAcomponentData[2].append(A);
        }
}

//read YUV422 data
void ImageData::readDataFromYUY2(){
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            //extract Y data
            YUVAcomponentData[0].append(dataByte[index]);
            //extract U data
            if((index/2)%2)
            {
               YUVAcomponentData[1].append(dataByte[index+1]);
               YUVAcomponentData[1].append(dataByte[index+1]);
            }
            else
            {
               YUVAcomponentData[2].append(dataByte[index+1]);
               YUVAcomponentData[2].append(dataByte[index+1]);
            }
            YUVAcomponentData[3].append(0xff);
        }
}
void ImageData::readDataFromVYUY(){
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            //extract Y data
            YUVAcomponentData[0].append(dataByte[index+1]);
            //extract U data
            if((index/2)%2)
            {
               YUVAcomponentData[1].append(dataByte[index]);
               YUVAcomponentData[1].append(dataByte[index]);
            }
            else
            {
               YUVAcomponentData[2].append(dataByte[index]);
               YUVAcomponentData[2].append(dataByte[index]);
            }
        }
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromYVYU(){
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*bytesPerPixes*j;
            //extract Y data
            YUVAcomponentData[0].append(dataByte[index]);
            //extract U data
            if((index/2)%2)
            {
               YUVAcomponentData[2].append(dataByte[index+1]);
               YUVAcomponentData[2].append(dataByte[index+1]);
            }
            else
            {
               YUVAcomponentData[1].append(dataByte[index+1]);
               YUVAcomponentData[1].append(dataByte[index+1]);
            }
            YUVAcomponentData[3].append(0xff);
        }
}
void ImageData:: readDataFromP208(){
    char* Ypointer=dataByte.data();
    //extract Y data
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    char* YUpointer=Ypointer+imageSize.width()*imageSize.height();
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*bytesPerPixes*j;
            //extract U data
            YUVAcomponentData[1].append(YUpointer[index]);
            YUVAcomponentData[1].append(YUpointer[index]);
            YUVAcomponentData[2].append(YUpointer[index+1]);
            YUVAcomponentData[2].append(YUpointer[index+1]);
        }
}
void ImageData::readDataFrom422H(){
    char* Ypointer=dataByte.data();
    //extract Y data
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    char* Upointer=Ypointer+imageSize.width()*imageSize.height();
    int UbytesPerPixes=1;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*UbytesPerPixes*j;
            //extract U data
            YUVAcomponentData[1].append(Upointer[index]);
            YUVAcomponentData[1].append(Upointer[index]);
        }
    char* Vpointer=Upointer+imageSize.width()*imageSize.height()/2;
    int VbytesPerPixes=1;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*VbytesPerPixes*j;
            //extract U data
            YUVAcomponentData[2].append(Vpointer[index]);
            YUVAcomponentData[2].append(Vpointer[index]);
        }
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromY210(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*bytesPerPixes*j;
            //extract Y data
            char Y=((dataByte[index]+(dataByte[index+1]<<8))&0x3ff)/(qPow(2,10)-1)*255;
            char UV=((dataByte[index+2]+(dataByte[index+3]<<8))&0x3ff)/(qPow(2,10)-1)*255;
            YUVAcomponentData[0].append(Y);
            //extract U V data
            if(((index/2)%2)==0)
            {
                YUVAcomponentData[1].append(UV);
                YUVAcomponentData[1].append(UV);
            }
            else
            {
                YUVAcomponentData[2].append(UV);
                YUVAcomponentData[2].append(UV);
            }
            YUVAcomponentData[3].append(0xff);
        }
}
void ImageData::readDataFromY216(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*bytesPerPixes*j;
            //extract Y data
            char Y=(dataByte[index]+(dataByte[index+1]<<8))/(qPow(2,10)-1)*255;
            char UV=(dataByte[index+2]+(dataByte[index+3]<<8))/(qPow(2,10)-1)*255;
            YUVAcomponentData[0].append(Y);
            //extract U V data
            if(((index/2)%2)==0)
            {
                YUVAcomponentData[1].append(UV);
                YUVAcomponentData[1].append(UV);
            }
            else
            {
                YUVAcomponentData[2].append(UV);
                YUVAcomponentData[2].append(UV);
            }
            YUVAcomponentData[3].append(0xff);
        }
}
void ImageData::readDataFromYV16(){
    char* Ypointer=dataByte.data();
    //extract Y data
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height();
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height()/2);
    char* Upointer=Vpointer+imageSize.width()*imageSize.height()/2;
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height()/2);
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromP010(){
    char* Ypointer=dataByte.data();
    //extract Y data
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*bytesPerPixes*j;
            char Y=((Ypointer[index]+(Ypointer[index+1]<<8))&0x3ff)/(qPow(2,10)-1)*255;
            YUVAcomponentData[0].append(Y);
        }
    char* UVpointer=Ypointer+imageSize.width()*imageSize.height();
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*bytesPerPixes*j;
            char U=((UVpointer[index]+(UVpointer[index+1]<<8))&0x3ff)/(qPow(2,10)-1)*255;
            char V=((UVpointer[index+2]+(UVpointer[index+3]<<8))&0x3ff)/(qPow(2,10)-1)*255;
            //extract U data
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            //extract V data
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
        }
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromP016(){
    char* Ypointer=dataByte.data();
    //extract Y data
    int YbytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*YbytesPerPixes*j;
            char Y=((Ypointer[index]+(Ypointer[index+1]<<8))&0x3ff)/(qPow(2,10)-1)*255;
            YUVAcomponentData[0].append(Y);
        }
    char* UVpointer=Ypointer+imageSize.width()*imageSize.height();
    int UVbytesPerPixes=4;
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*UVbytesPerPixes*j;
            char U=(UVpointer[index]+(UVpointer[index+1]<<8))/(qPow(2,16)-1)*255;
            char V=(UVpointer[index+2]+(UVpointer[index+3]<<8))/(qPow(2,16)-1)*255;
            //extract U data
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            //extract V data
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
        }
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}

//read YUV420 data
void ImageData::readDataFromNV12(){
    qDebug("file data size %d",dataByte.size());
    char* Ypointer=dataByte.data();
    Q_ASSERT(Ypointer!=Q_NULLPTR);
    //extract Y data
    int YbytesPerPixes=1;
    for(int i=0;i<imageSize.height();i++)
        for(int j=0;j<imageSize.width();j++)
        {
            int index=i*imageSize.width()*YbytesPerPixes+j;
            //qDebug("Y data index %d",index);
            char Y=Ypointer[index];
            YUVAcomponentData[0].append(Y);
        }
    char* UVpointer=Ypointer+imageSize.width()*imageSize.height();
    Q_ASSERT(UVpointer!=Q_NULLPTR);
    int UVbytesPerPixes=2;
    for(int i=0;i<imageSize.height()/2;i++)
    {
        QByteArray bitCopy[2];
        bitCopy->clear();
        for(int j=0;j<imageSize.width()/2;j++)
        {
            int index=i*imageSize.width()+j*UVbytesPerPixes;
            qDebug("UV data index %d",index);
            char U=UVpointer[index];
            char V=UVpointer[index+1];
            //extract U data
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            bitCopy[0].append(U);
            bitCopy[0].append(U);
            //extract V data
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
            bitCopy[1].append(V);
            bitCopy[1].append(V);
        }
        YUVAcomponentData[1].append(bitCopy[0]);
        YUVAcomponentData[2].append(bitCopy[1]);
    }
    YUVAcomponentData[3].append(imageSize.width()*imageSize.height(),0xff);
}
void ImageData::readDataFromNV21(){
    qDebug("file data size %d",dataByte.size());
    char* Ypointer=dataByte.data();
    Q_ASSERT(Ypointer!=Q_NULLPTR);
    //extract Y data
    int YbytesPerPixes=1;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*YbytesPerPixes+j;
            qDebug("data index %d",index);
            char Y=Ypointer[index];
            YUVAcomponentData[0].append(Y);
        }
    char* UVpointer=Ypointer+imageSize.width()*imageSize.height();
    Q_ASSERT(UVpointer!=Q_NULLPTR);
    int UVbytesPerPixes=2;
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*UVbytesPerPixes;
            char V=UVpointer[index];
            char U=UVpointer[index+1];
            //extract U data
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            //extract V data
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
        }
    YUVAcomponentData[3].append(imageSize.width()*imageSize.height(),0xff);
}
void ImageData::readDataFromYV12(){
    char* Ypointer=dataByte.data();
    //extract Y data
    int YbytesPerPixes=1;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*YbytesPerPixes*j;
            char Y=Ypointer[index];
            YUVAcomponentData[0].append(Y);
        }
    char* Upointer=Ypointer+imageSize.width()*imageSize.height();
    int UbytesPerPixes=1;
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*UbytesPerPixes*j;
            char U=Upointer[index];
            //extract U data
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
        }
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height()/4;
    int VbytesPerPixes=1;
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*VbytesPerPixes*j;
            char V=Vpointer[index];
            //extract V data
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
        }
    YUVAcomponentData[3].append(imageSize.width()*imageSize.height(),0xff);
}
void ImageData::readDataFromI420(){
    char* Ypointer=dataByte.data();
    //extract Y data
    int YbytesPerPixes=1;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*YbytesPerPixes*j;
            char Y=Ypointer[index];
            YUVAcomponentData[0].append(Y);
        }
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height();
    int VbytesPerPixes=1;
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*VbytesPerPixes*j;
            char V=Vpointer[index];
            //extract U data
            YUVAcomponentData[1].append(V);
            YUVAcomponentData[1].append(V);
            YUVAcomponentData[1].append(V);
            YUVAcomponentData[1].append(V);
        }
    char* Upointer=Ypointer+imageSize.width()*imageSize.height()/4;
    int UbytesPerPixes=1;
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*UbytesPerPixes*j;
            char U=Upointer[index];
            //extract V data
            YUVAcomponentData[2].append(U);
            YUVAcomponentData[2].append(U);
            YUVAcomponentData[2].append(U);
            YUVAcomponentData[2].append(U);
        }
    YUVAcomponentData[3].append(imageSize.width()*imageSize.height(),0xff);
}
void ImageData::readDataFromI010(){
    char* Ypointer=dataByte.data();
    //extract Y data
    int YbytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*YbytesPerPixes*j;
            char Y=((Ypointer[index]+(Ypointer[index+1]<<8))&0x3ff)/(qPow(2,10)-1)*255;
            YUVAcomponentData[0].append(Y);
        }
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height();
    int VbytesPerPixes=2;
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*VbytesPerPixes*j;
            char V=((Vpointer[index]+(Vpointer[index+1]<<8))&0x3ff)/(qPow(2,10)-1)*255;
            //extract V data
            YUVAcomponentData[1].append(V);
            YUVAcomponentData[1].append(V);
            YUVAcomponentData[1].append(V);
            YUVAcomponentData[1].append(V);
        }
    char* Upointer=Ypointer+imageSize.width()*imageSize.height()/4;
    int UbytesPerPixes=2;
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*UbytesPerPixes*j;
            char U=((Upointer[index]+(Upointer[index+1]<<8))&0x3ff)/(qPow(2,10)-1)*255;
            //extract U data
            YUVAcomponentData[2].append(U);
            YUVAcomponentData[2].append(U);
            YUVAcomponentData[2].append(U);
            YUVAcomponentData[2].append(U);
        }
    YUVAcomponentData[3].append(imageSize.width()*imageSize.height(),0xff);
}

//read YUV440 data
void ImageData::readDataFrom422V(){
    char* Ypointer=dataByte.data();
    //extract Y data
    YUVAcomponentData[0].resize(imageSize.width()*imageSize.height()/2);
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height();
    YUVAcomponentData[2].resize(imageSize.width()*imageSize.height()/2);
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height()/2);
    char* Upointer=Vpointer+imageSize.width()*imageSize.height()/2;
    YUVAcomponentData[1].resize(imageSize.width()*imageSize.height()/2);
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height()/2);
    YUVAcomponentData[3].append(imageSize.width()*imageSize.height(),0xff);
}

//read YUV440 data
void ImageData::readDataFromNV11(){
    char* Ypointer=dataByte.data();
    //extract Y data
    int YbytesPerPixes=1;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*YbytesPerPixes*j;
            char Y=Ypointer[index];
            YUVAcomponentData[0].append(Y);
        }
    char* UVpointer=Ypointer+imageSize.width()*imageSize.height();
    int UVbytesPerPixes=2;
    for(int i=0;i<imageSize.width()/2;i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*UVbytesPerPixes*j;
            char V=UVpointer[index];
            char U=UVpointer[index+1];
            //extract U data
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            YUVAcomponentData[1].append(U);
            //extract V data
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
            YUVAcomponentData[2].append(V);
        }
    YUVAcomponentData[3].append(imageSize.width()*imageSize.height(),0xff);
}
void ImageData::readDataFrom411P(){
    char* Ypointer=dataByte.data();
    //extract Y data
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height()/4;
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height()/4);
    char* Upointer=Vpointer+imageSize.width()*imageSize.height()/4;
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height()/4);
    YUVAcomponentData[3].append(imageSize.width()*imageSize.height(),0xff);
}
void ImageData::readDataFrom411R(){
    qDebug("format 411R is deplicated");
}

//read RGB data
void ImageData::readDataFromRGBA(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            //extract R data
            RGBAcomponentData[0].append(dataByte[index]);
            //extract G data
            RGBAcomponentData[1].append(dataByte[index+1]);
            //extract B data
            RGBAcomponentData[2].append(dataByte[index+2]);
            //extract A data,default 0xff while no A component
            RGBAcomponentData[3].append(dataByte[index+3]);
        }
}
void ImageData::readDataFromBGRA(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*bytesPerPixes*j;
            //extract B data
            RGBAcomponentData[2].append(dataByte[index]);
            //extract G data
            RGBAcomponentData[1].append(dataByte[index+1]);
            //extract R data
            RGBAcomponentData[0].append(dataByte[index+2]);
            //extract A data,default 0xff while no A component
            RGBAcomponentData[3].append(dataByte[index+3]);
        }
}
void ImageData::readDataFromARGB(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*bytesPerPixes*j;
            //extract A data,default 0xff while no A component
            RGBAcomponentData[3].append(dataByte[index]);
            //extract R data
            RGBAcomponentData[0].append(dataByte[index+1]);
            //extract G data
            RGBAcomponentData[1].append(dataByte[index+2]);
            //extract B data
            RGBAcomponentData[2].append(dataByte[index+3]);
        }
}
void ImageData::readDataFromABGR(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            //extract A data
            RGBAcomponentData[3].append(dataByte[index]);
            //extract B data
            RGBAcomponentData[2].append(dataByte[index+1]);
            //extract G data
            RGBAcomponentData[1].append(dataByte[index+2]);
            //extract R data,default 0xff while no A component
            RGBAcomponentData[0].append(dataByte[index+3]);
        }
}
void ImageData::readDataFromRGBX(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            //extract R data
            RGBAcomponentData[0].append(dataByte[index]);
            //extract G data
            RGBAcomponentData[1].append(dataByte[index+1]);
            //extract B data
            RGBAcomponentData[2].append(dataByte[index+2]);
            //extract A data,default 0xff while no A component
            RGBAcomponentData[3].append(0xff);
        }
}
void ImageData::readDataFromBGRX(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            //extract B data
            RGBAcomponentData[2].append(dataByte[index]);
            //extract G data
            RGBAcomponentData[1].append(dataByte[index+1]);
            //extract R data
            RGBAcomponentData[0].append(dataByte[index+2]);
            //extract A data,default 0xff while no A component
            RGBAcomponentData[3].append(0xff);
        }
}
void ImageData::readDataFromXRGB(){
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            //extract A data ,default 0xff while no A component
            RGBAcomponentData[3].append(0xff);
            //extract R data
            RGBAcomponentData[0].append(dataByte[index+1]);
            //extract G data
            RGBAcomponentData[1].append(dataByte[index+2]);
            //extract B data
            RGBAcomponentData[2].append(dataByte[index+3]);
        }
}
void ImageData::readDataFromRGBP(){
    char* Rpointer=dataByte.data();
    char* Gpointer=Rpointer+imageSize.width()*imageSize.height();
    char* Bpointer=Gpointer+imageSize.width()*imageSize.height();
    RGBAcomponentData[0].resize(imageSize.height());
    memcpy(RGBAcomponentData[0].data(),Rpointer,imageSize.width()*imageSize.height());
    RGBAcomponentData[1].resize(imageSize.height());
    memcpy(RGBAcomponentData[1].data(),Gpointer,imageSize.width()*imageSize.height());
    RGBAcomponentData[2].resize(imageSize.height());
    memcpy(RGBAcomponentData[2].data(),Bpointer,imageSize.width()*imageSize.height());
    RGBAcomponentData[3].resize(imageSize.height());
    memset(RGBAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromBGRP(){
    char* Bpointer=dataByte.data();
    char* Gpointer=Bpointer+imageSize.width()*imageSize.height();
    char* Rpointer=Gpointer+imageSize.width()*imageSize.height();
    memcpy(RGBAcomponentData[0].data(),Rpointer,imageSize.width()*imageSize.height());
    memcpy(RGBAcomponentData[1].data(),Gpointer,imageSize.width()*imageSize.height());
    memcpy(RGBAcomponentData[2].data(),Bpointer,imageSize.width()*imageSize.height());
    memset(RGBAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFromRGB565(){
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            int value=dataByte[index]+(dataByte[index+1]<<8);
            char R=value&0x1f;
            char G=value&0x7d0;
            char B=value&0xf8;
            //extract R data
            RGBAcomponentData[0].append(R);
            //extract G data
            RGBAcomponentData[1].append(G);
            //extract B data
            RGBAcomponentData[2].append(B);
            //extract A data ,default 0xff while no A component
            RGBAcomponentData[3].append(0xff);
        }
}
void ImageData::readDataFromBGR565(){
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            int value=dataByte[index]+(dataByte[index+1]<<8);
            char B=value&0x1f;
            char G=value&0x7d0;
            char R=value&0xf8;
            //extract R data
            RGBAcomponentData[0].append(R);
            //extract G data
            RGBAcomponentData[1].append(G);
            //extract B data
            RGBAcomponentData[2].append(B);
            //extract A data ,default 0xff while no A component
            RGBAcomponentData[3].append(0xff);
        }
}
void ImageData::readDataFromARGB64(){
    char* Apointer=dataByte.data();
    char* Rpointer=Apointer+imageSize.width()*imageSize.height();
    char* Gpointer=Rpointer+imageSize.width()*imageSize.height();
    char* Bpointer=Gpointer+imageSize.width()*imageSize.height();
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            int A=(Apointer[index]+(Apointer[index+1]<<8))/(qPow(2,16)-1)*255;
            int R=(Rpointer[index]+(Rpointer[index+1]<<8))/(qPow(2,16)-1)*255;
            int G=(Gpointer[index]+(Gpointer[index+1]<<8))/(qPow(2,16)-1)*255;
            int B=(Bpointer[index]+(Bpointer[index+1]<<8))/(qPow(2,16)-1)*255;
            RGBAcomponentData[0].append(R);
            //extract G data
            RGBAcomponentData[1].append(G);
            //extract B data
            RGBAcomponentData[2].append(B);
            //extract A data ,default 0xff while no A component
            RGBAcomponentData[3].append(A);

        }
}
void ImageData::readDataFromABGR64(){
    char* Apointer=dataByte.data();
    char* Bpointer=Apointer+imageSize.width()*imageSize.height();
    char* Gpointer=Bpointer+imageSize.width()*imageSize.height();
    char* Rpointer=Gpointer+imageSize.width()*imageSize.height();
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            int A=(Apointer[index]+(Apointer[index+1]<<8))/(qPow(2,16)-1)*255;
            int R=(Rpointer[index]+(Rpointer[index+1]<<8))/(qPow(2,16)-1)*255;
            int G=(Gpointer[index]+(Gpointer[index+1]<<8))/(qPow(2,16)-1)*255;
            int B=(Bpointer[index]+(Bpointer[index+1]<<8))/(qPow(2,16)-1)*255;
            RGBAcomponentData[0].append(R);
            //extract G data
            RGBAcomponentData[1].append(G);
            //extract B data
            RGBAcomponentData[2].append(B);
            //extract A data ,default 0xff while no A component
            RGBAcomponentData[3].append(A);

        }
}
void ImageData::readDataFromAR30(){
    char* dataPointer=dataByte.data();
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            int value=dataPointer[index]+(dataPointer[index+1]<<8)+(dataPointer[index+1]<<16)+(dataPointer[index+1]<<24);
            int A=(value&0xc)/(qPow(2,2)-1)*255;
            int R=(value&0x3ff)/(qPow(2,10)-1)*255;
            int G=(value&(0x3ff<<10))/(qPow(2,10)-1)*255;
            int B=(value&(0x3ff<<20))/(qPow(2,10)-1)*255;
            RGBAcomponentData[0].append(R);
            //extract G data
            RGBAcomponentData[1].append(G);
            //extract B data
            RGBAcomponentData[2].append(B);
            //extract A data ,default 0xff while no A component
            RGBAcomponentData[3].append(A);

        }
}
void ImageData::readDataFromAB30(){
    char* dataPointer=dataByte.data();
    int bytesPerPixes=4;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            int value=dataPointer[index]+(dataPointer[index+1]<<8)+(dataPointer[index+1]<<16)+(dataPointer[index+1]<<24);
            char A=(value&0xc)/(qPow(2,2)-1)*255;
            char B=(value&0x3ff)/(qPow(2,10)-1)*255;
            char G=(value&(0x3ff<<10))/(qPow(2,10)-1)*255;
            char R=(value&(0x3ff<<20))/(qPow(2,10)-1)*255;
            RGBAcomponentData[0].append(R);
            //extract G data
            RGBAcomponentData[1].append(G);
            //extract B data
            RGBAcomponentData[2].append(B);
            //extract A data ,default 0xff while no A component
            RGBAcomponentData[3].append(A);

        }
}

//read GRAY data
void ImageData::readDataFromY16(){
    char* dataPointer=dataByte.data();
    int bytesPerPixes=2;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            int value=dataPointer[index]+(dataPointer[index+1]<<8);
            char Y=value/(qPow(2,16)-1)*255;
            RGBAcomponentData[0].append(Y);
            //extract G data
            RGBAcomponentData[1].append(0xff);
            //extract B data
            RGBAcomponentData[2].append(0xff);
            //extract A data ,default 0xff while no A component
            RGBAcomponentData[3].append(0xff);
        }
}
void ImageData::readDataFromY8(){
    char* dataPointer=dataByte.data();
    int bytesPerPixes=1;
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=(i*imageSize.width()+j)*bytesPerPixes;
            char Y=dataPointer[index];
            RGBAcomponentData[0].append(Y);
            //extract G data
            RGBAcomponentData[1].append(0xff);
            //extract B data
            RGBAcomponentData[2].append(0xff);
            //extract A data ,default 0xff while no A component
            RGBAcomponentData[3].append(0xff);
        }
}
void ImageData::readDataFromY800(){
    readDataFromY8();
}

