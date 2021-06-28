#include "imagedata.h"

ImageData::ImageData(QString image,QImgFmt format)
{
    file=image;
    QFile file(image);
    file.open(QIODevice::ReadOnly);
    dataByte=file.readAll();
    file.close();
}
void ImageData::readComponentData()
{

}
