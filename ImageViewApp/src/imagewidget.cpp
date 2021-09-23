#include "imagewidget.h"


ImageWidget::ImageWidget(QWidget *parent) : QWidget(parent)
{
    imageFileVector.clear();
    showMode=0;
}
ImageWidget::~ImageWidget()
{

}

void ImageWidget::paintEvent(QPaintEvent* event)
{
    // 指定“绘图设备“为本窗口
    QPainter painter(this);
    // 启用抗锯齿(反走样)
    painter.setRenderHint(QPainter::Antialiasing, true);
    //创建画刷
    QBrush brush(QColor(255, 255, 255), Qt::Dense4Pattern);
    //使用画刷
    painter.setBrush(brush);
    painter.drawRect(rect());
    // 指定要绘制的图片（将图片路径替换为有效的图片路径）
    for(int i=0;i<imageFileVector.size();i++)
    {
        QFileInfo fileinfo = QFileInfo(imageFileVector[i]);
#if 0
        //文件名
        QString file_name = fileinfo.fileName();
        //绝对路径
        QString file_path = fileinfo.absolutePath();
#endif
        //文件后缀
        QString file_suffix = fileinfo.suffix();
        if(file_suffix.contains("png",Qt::CaseInsensitive) ||
                file_suffix.contains("jpg",Qt::CaseInsensitive) ||
                file_suffix.contains("jpeg",Qt::CaseInsensitive) ||
                file_suffix.contains("gif",Qt::CaseInsensitive) ||
                file_suffix.contains("bmp",Qt::CaseInsensitive))
        {
            QImage image(imageFileVector[i]);
            QRect rect;
            chooseBestRect(rect,image);
            painter.drawImage(rect,image);
        }
        else if(file_suffix.contains("rgba",Qt::CaseInsensitive)||
                file_suffix.contains("rgb",Qt::CaseInsensitive))
        {
            QSize iSize(imageWidth,imageHeight);
            QFile file(imageFileVector[i]);
            file.open(QIODevice::ReadOnly);
            QByteArray srcByte=file.readAll();
            file.close();
            QImage image;
            if(imageFormat==IMAGE_FORMAT_RGBA)
                image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_RGBA8888);
            else if(imageFormat==IMAGE_FORMAT_ARGB)
                image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_ARGB32);
            else if(imageFormat==IMAGE_FORMAT_ARGB)
                image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_ARGB32);
            else if(imageFormat==IMAGE_FORMAT_RGBX)
                image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_RGB32);
            else if(imageFormat==IMAGE_FORMAT_AR30)
                image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_A2RGB30_Premultiplied);
            else if(imageFormat==IMAGE_FORMAT_AB30)
                image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_A2BGR30_Premultiplied);
            else if(imageFormat==IMAGE_FORMAT_RGB24)
                image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_RGB888);
            QRect rect;
            chooseBestRect(rect,image);
            qDebug("draw rect (%d,%d,%d,%d)",rect.left(),rect.top(),rect.right(),rect.bottom());
            painter.drawImage(rect,image);
        }
        else
        {
            qDebug("start draw yuv file ");
            ImageHander ihander((ImgFormat)imageFormat);
            ProcessParamsBuffer pparms;
            memset(&pparms,0,sizeof(ProcessParamsBuffer));
            pparms.flag=IMAGE_PROCESS_TRANFER;
            pparms.srcFormat=(ImgFormat)imageFormat;
            pparms.srcWidth=imageWidth;
            pparms.srcHeight=imageHeight;
            pparms.dstFormat=IMAGE_FORMAT_RGBA;
            unsigned int srcSize=caculateImageSize(imageWidth,imageHeight,imageFormat);
            unsigned char* srcImage=(unsigned char*)malloc(srcSize);
            readFileToMem(imageFileVector[i].toStdString().c_str(),srcSize,srcImage);
            pparms.srcData=srcImage;
            unsigned int dstSize=caculateImageSize(imageWidth,imageHeight,IMAGE_FORMAT_RGBA);
            unsigned char* dstImage=(unsigned char*)malloc(dstSize);
            pparms.dstData=dstImage;
            ihander.ProcessImage(pparms);
            QImage image(dstImage,imageWidth,imageHeight,QImage::Format_RGBA8888);
            QRect rect;
            chooseBestRect(rect,image);
            qDebug("draw rect (%d,%d,%d,%d)",rect.left(),rect.top(),rect.right(),rect.bottom());
            painter.drawImage(rect,image);
            free(srcImage);
            free(dstImage);
        }
    }
}
void ImageWidget::chooseBestRect(QRect& rect,QImage& image)
{
    int wWidth=width();
    int wheight=height();
    float imageRatio=image.height()*1.0/image.width();
    float widgetRatio=wheight*1.0/wWidth;
    if(widgetRatio<imageRatio)
    {
        int w=wheight/imageRatio;
        int h=wheight;
        int top=0;
        int left=(wWidth-w)/2;
        int bottom=h;
        int right=(wWidth+w)/2;
        rect.setTop(top);
        rect.setLeft(left);
        rect.setBottom(bottom);
        rect.setRight(right);
    }
    else
    {
        int w=wWidth;
        int h=wWidth/imageRatio;
        int top=(wheight-h)/2;
        int left=0;
        int bottom=(wheight+h)/2;
        int right=w;
        rect.setTop(top);
        rect.setLeft(left);
        rect.setBottom(bottom);
        rect.setRight(right);
    }
}

void ImageWidget::addImage(const QString imagePath)
{
    if(showMode==0)
    {
        imageFileVector.clear();
    }
    imageFileVector.push_back(imagePath);
}

void ImageWidget::setShowMode(int mode)
{
    showMode=mode;
}
void ImageWidget::setImageWidth(int width)
{
    imageWidth=width;
}
void ImageWidget::setImageHeight(int height)
{
    imageHeight=height;
}
void ImageWidget::setImageFormat(int format)
{
    imageFormat=format;
}
