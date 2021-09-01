#include "imagewidget.h"

QMap<QString,ImgFormat> formatStringMap={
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
    {"YUY2(YUYV)",IMAGE_FORMAT_YUY2},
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
    {"YV12(IMC3)",IMAGE_FORMAT_YV12},
    {"I420(IYUV)",IMAGE_FORMAT_I420},
    {"I010",IMAGE_FORMAT_I010},
    {"422V",IMAGE_FORMAT_422V},
    {"NV11",IMAGE_FORMAT_NV11},
    {"411P",IMAGE_FORMAT_411P},
    {"411R",IMAGE_FORMAT_411R},

    // RGB series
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
                file_suffix.contains("bmp",Qt::CaseInsensitive)                )
        {
            QImage image(imageFileVector[i]);
            QRect rect;
            chooseBestRect(rect,image);
            painter.drawImage(rect,image);
        }
        else
        {
            qDebug("start draw yuv file ");
            QSize iSize(imageWidth,imageHeight);
            QFile file(imageFileVector[i]);
            file.open(QIODevice::ReadOnly);
            QByteArray srcByte=file.readAll();
            file.close();
            int size=imageWidth*imageHeight*3;
            uchar* dstByte=(uchar*)new char[size];
            ImageHander ihander((ImgFormat)imageFormat);
            ProcessParamsBuffer pparms;
            memset(&pparms,0,sizeof(ProcessParamsBuffer));
            pparms.flag=IMAGE_PROCESS_TRANFER;
            pparms.srcData=(uchar*)srcByte.data();
            pparms.srcFormat=(ImgFormat)imageFormat;
            pparms.dstData=(uchar*)dstByte;
            pparms.dstFormat=IMAGE_FORMAT_RGBA;
            ihander.ProcessImage(pparms);
            QImage image(dstByte,imageWidth,imageHeight,QImage::Format_RGB888);
            QRect rect;
            chooseBestRect(rect,image);
            qDebug("draw rect (%d,%d,%d,%d)",rect.left(),rect.top(),rect.right(),rect.bottom());
            painter.drawImage(rect,image);
            delete [] dstByte;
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
