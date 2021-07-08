#include "imagedata.h"

ImageData::ImageData(QString image,QImgFmt format,QSize size)
{
    file=image;
    //make sure width and height is even not odd

    int width=size.width()%2?size.width()-1:size.width();
    int height=size.height()%2?size.height()-1:size.height();
    imageSize.setWidth(width);
    imageSize.setHeight(height);
    imageFormat=format;
    memset(&sizePerPixes,0,sizeof(sizePerPixes));
    QFile file(image);
    file.open(QIODevice::ReadOnly);
    dataByte=file.readAll();
    file.close();
}
void ImageData::ImageData::readYUVAcomponentData()
{

}

void ImageData::getImageMemInfo()
{
    int i=0;
    switch (imageFormat) {
    case IMAGE_FORMAT_YUV:

        break;
    case IMAGE_FORMAT_AYUV:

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
    case IMAGE_FORMAT_BGR565:

        break;
    case IMAGE_FORMAT_RGB565:

        break;
    case IMAGE_FORMAT_YUY2:

        break;
    case IMAGE_FORMAT_VYUY:

        break;
    case IMAGE_FORMAT_YVYU:

        break;
    case IMAGE_FORMAT_Y410:

        break;
    case IMAGE_FORMAT_Y416:

        break;
    case IMAGE_FORMAT_Y210:

        break;
    case IMAGE_FORMAT_Y216:

        break;
    case  IMAGE_FORMAT_Y16:

        break;
    case IMAGE_FORMAT_Y800:
    case IMAGE_FORMAT_Y8:

        break;
    case IMAGE_FORMAT_444P:

        break;
    case IMAGE_FORMAT_YV24:

    case IMAGE_FORMAT_YV32:

        break;
    case IMAGE_FORMAT_P208:

        break;
    case IMAGE_FORMAT_422H:

        break;
    case IMAGE_FORMAT_YV16:

        break;
    case IMAGE_FORMAT_P010:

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
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height());
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height());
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
void ImageData::readDataFromYUV2(){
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
    for(int i=0;i<imageSize.width()/2;i++)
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
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height()/2);
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height()/2;
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height()/2);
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
        for(int j=0;j<imageSize.height()/2;j++)
        {
            int index=i*imageSize.width()*UVbytesPerPixes*j;
            char U=UVpointer[index];
            char V=UVpointer[index+1];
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
void ImageData::readDataFromNV21(){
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
        for(int j=0;j<imageSize.height()/2;j++)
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
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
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
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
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
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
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
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}

//read YUV440 data
void ImageData::readDataFrom422V(){
    char* Ypointer=dataByte.data();
    //extract Y data
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height();
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height()/2);
    char* Upointer=Vpointer+imageSize.width()*imageSize.height()/2;
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height()/2);
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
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
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
}
void ImageData::readDataFrom411P(){
    char* Ypointer=dataByte.data();
    //extract Y data
    memcpy(YUVAcomponentData[0].data(),Ypointer,imageSize.width()*imageSize.height());
    char* Vpointer=Ypointer+imageSize.width()*imageSize.height()/4;
    memcpy(YUVAcomponentData[2].data(),Vpointer,imageSize.width()*imageSize.height()/4);
    char* Upointer=Vpointer+imageSize.width()*imageSize.height()/4;
    memcpy(YUVAcomponentData[1].data(),Upointer,imageSize.width()*imageSize.height()/4);
    memset(YUVAcomponentData[3].data(),0xff,imageSize.width()*imageSize.height());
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
    memcpy(RGBAcomponentData[0].data(),Rpointer,imageSize.width()*imageSize.height());
    memcpy(RGBAcomponentData[1].data(),Gpointer,imageSize.width()*imageSize.height());
    memcpy(RGBAcomponentData[2].data(),Bpointer,imageSize.width()*imageSize.height());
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*j;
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
    for(int i=0;i<imageSize.width();i++)
        for(int j=0;j<imageSize.height();j++)
        {
            int index=i*imageSize.width()*j;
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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
            int index=i*imageSize.width()*bytesPerPixes*j;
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

