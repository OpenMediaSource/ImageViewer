#include "imagecanvas.h"
#include "imagehander.h"
#include "imageutils.h"
#if 0
QImage supported foramat
BMP	Windows Bitmap	Read/write
GIF	Graphic Interchange Format (optional)	Read
JPG	Joint Photographic Experts Group	Read/write
JPEG	Joint Photographic Experts Group	Read/write
PNG	Portable Network Graphics	Read/write
PBM	Portable Bitmap	Read
PGM	Portable Graymap	Read
PPM	Portable Pixmap	Read/write
XBM	X11 Bitmap	Read/write
XPM	X11 Pixmap	Read/write
#endif
ImageCanvas::ImageCanvas(QWidget *parent) : QWidget(parent)
{
    imagefile="";
    imageWidth=640;
    imageHeight=480;
    imageFormat=IMAGE_FORMAT_PNG;
}
ImageCanvas::~ImageCanvas()
{

}

void ImageCanvas::paintEvent(QPaintEvent* event)
{
    if(imagefile.isEmpty()==false)
        drawCanvas();
    // else
    //     clearCanvas();
}
QRect ImageCanvas::chooseBestRect()
{
    QRect rect;
    int wWidth=width();
    int wheight=height();
    float imageRatio=imageHeight*1.0/imageWidth;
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
        int h=wWidth*imageRatio;
        int top=(wheight-h)/2;
        int left=0;
        int bottom=(wheight+h)/2;
        int right=w;
        rect.setTop(top);
        rect.setLeft(left);
        rect.setBottom(bottom);
        rect.setRight(right);
    }
    return  rect;
}
void ImageCanvas::clearCanvas()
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
}
void ImageCanvas::drawCanvas()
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
    // painter.scale(scaleFactor,scaleFactor);
    // 指定要绘制的图片（将图片路径替换为有效的图片路径）
    QFileInfo fileinfo = QFileInfo(imagefile);
#if 0
    //文件名
    QString file_name = fileinfo.fileName();
    //绝对路径
    QString file_path = fileinfo.absolutePath();
#endif
    //文件后缀
    QString file_suffix = fileinfo.suffix();
    if (file_suffix.contains("png", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_PNG;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else if (file_suffix.contains("jpg", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_JPEG;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else if (file_suffix.contains("jpeg", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_JPEG;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else if (file_suffix.contains("gif", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_GIF;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else if (file_suffix.contains("ppm", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_PPM;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else if (file_suffix.contains("pbm", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_PBM;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else if (file_suffix.contains("xbm", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_XBM;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else if (file_suffix.contains("xpm", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_XPM;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else if (file_suffix.contains("pgm", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_PGM;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else if (file_suffix.contains("bmp", Qt::CaseInsensitive))
    {
        imageFormat=IMAGE_FORMAT_BMP;
        emit freshImageFormat(imageFormat);
        drawNormalCanvas(painter);
    }
    else
    {
        if (checkImageSize() == 0)
        {
            QRect rect = chooseBestRect();
            if(isRGBFormat((ImgFormat)imageFormat))
                drawRGBCanvas(painter, rect);
            else if(isYUVFormat((ImgFormat)imageFormat))
                drawYUVCanvas(painter, rect);
            else if(isRAWFormat((ImgFormat)imageFormat))
                drawRAWCanvas(painter, rect);
        }
    }
}
void ImageCanvas::drawRGBCanvas(QPainter& painter,QRect& rect)
{
    QSize iSize(imageWidth,imageHeight);
    QFile file(imagefile);
    file.open(QIODevice::ReadOnly);
    QByteArray srcByte=file.readAll();
    file.close();
    QImage image;
    unsigned char* imagePtr=NULL;
    if(imageFormat==IMAGE_FORMAT_RGBA)
        image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_RGBA8888);
    else if(imageFormat==IMAGE_FORMAT_RGBX)
        image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_RGBX8888);
    else if(imageFormat==IMAGE_FORMAT_RGB24)
        image=QImage((uchar*)srcByte.data(),imageWidth,imageHeight,QImage::Format_RGB888);
    else
    {
        ImageHander ihander((ImgFormat)imageFormat);
        ProcessParamsBuffer pparms;
        memset(&pparms,0,sizeof(ProcessParamsBuffer));
        pparms.processType=IMAGE_PROCESS_TRANFER;
        pparms.transBuffer.srcFormat=(ImgFormat)imageFormat;
        pparms.transBuffer.width=imageWidth;
        pparms.transBuffer.height=imageHeight;
        pparms.transBuffer.dstFormat=IMAGE_FORMAT_RGBA;
        pparms.transBuffer.srcData=(uchar*)srcByte.data();
        unsigned int dstSize=caculateImageSize(imageWidth,imageHeight,IMAGE_FORMAT_RGBA);
        unsigned char* imagePtr=(unsigned char*)malloc(dstSize);
        pparms.transBuffer.dstData=imagePtr;
        ihander.ProcessImage(pparms);
        image=QImage(imagePtr,imageWidth,imageHeight,QImage::Format_RGBA8888);
    }
    QString notice;
    notice.asprintf("draw rgb rect (%d,%d,%d,%d)", rect.left(), rect.top(), rect.right(), rect.bottom());
    qDebug() << notice;
    curImage=image;
    painter.drawImage(rect, image);
    if(imagePtr)
        free(imagePtr);
}
void ImageCanvas::drawYUVCanvas(QPainter& painter,QRect& rect)
{
    qDebug() << "start draw yuv file ";
    ImageHander ihander((ImgFormat)imageFormat);
    ProcessParamsBuffer pparms;
    memset(&pparms,0,sizeof(ProcessParamsBuffer));
    pparms.processType=IMAGE_PROCESS_TRANFER;
    pparms.transBuffer.srcFormat=(ImgFormat)imageFormat;
    pparms.transBuffer.width=imageWidth;
    pparms.transBuffer.height=imageHeight;
    pparms.transBuffer.dstFormat=IMAGE_FORMAT_RGBA;
    unsigned int srcSize=caculateImageSize(imageWidth,imageHeight,imageFormat);
    unsigned char* srcImage=(unsigned char*)malloc(srcSize);
    readFileToMem(imagefile.toStdString().c_str(),srcSize,srcImage);
    pparms.transBuffer.srcData=srcImage;
    unsigned int dstSize=caculateImageSize(imageWidth,imageHeight,IMAGE_FORMAT_RGBA);
    unsigned char* dstImage=(unsigned char*)malloc(dstSize);
    pparms.transBuffer.dstData=dstImage;
    ihander.ProcessImage(pparms);
    QImage image(dstImage, imageWidth, imageHeight, QImage::Format_RGBA8888);

    QString notice;
    notice.asprintf("draw yuv rect (%d,%d,%d,%d)", rect.left(), rect.top(), rect.right(), rect.bottom());
    qDebug() << notice;
    curImage=image;
    painter.drawImage(rect, image);
    free(srcImage);
    free(dstImage);
}

void ImageCanvas::drawRAWCanvas(QPainter& painter,QRect& rect)
{
    qDebug() << "start draw yuv file ";
    ImageHander ihander((ImgFormat)imageFormat);
    ProcessParamsBuffer pparms;
    memset(&pparms,0,sizeof(ProcessParamsBuffer));
    pparms.processType=IMAGE_PROCESS_TRANFER;
    pparms.transBuffer.srcFormat=(ImgFormat)imageFormat;
    pparms.transBuffer.width=imageWidth;
    pparms.transBuffer.height=imageHeight;
    pparms.transBuffer.dstFormat=IMAGE_FORMAT_RGBA;
    unsigned int srcSize=caculateImageSize(imageWidth,imageHeight,imageFormat);
    unsigned char* srcImage=(unsigned char*)malloc(srcSize);
    readFileToMem(imagefile.toStdString().c_str(),srcSize,srcImage);
    pparms.transBuffer.srcData=srcImage;
    unsigned int dstSize=caculateImageSize(imageWidth,imageHeight,IMAGE_FORMAT_RGBA);
    unsigned char* dstImage=(unsigned char*)malloc(dstSize);
    pparms.transBuffer.dstData=dstImage;
    ihander.ProcessImage(pparms);
    QImage image(dstImage, imageWidth, imageHeight, QImage::Format_RGBA8888);
    QString notice;
    notice.asprintf("draw RAW rect (%d,%d,%d,%d)", rect.left(), rect.top(), rect.right(), rect.bottom());
    qDebug() << notice;
    curImage=image;
    painter.drawImage(rect, image);
    free(srcImage);
    free(dstImage);
}
void ImageCanvas::drawNormalCanvas(QPainter& painter)
{
    QImage image(imagefile);
    curImage=image;
    imageWidth=image.width();
    imageHeight=image.height();
    emit freshImageWidth(imageWidth);
    emit freshImageHeight(imageHeight);
    QRect rect=chooseBestRect();
    painter.drawImage(rect,image);
}
void ImageCanvas::saveImagePath(QString path)
{
    int dotIndex = path.lastIndexOf(".");
    QString suffix="";
    if (dotIndex != -1) {
        suffix = path.right(path.length() - dotIndex-1);
    }
    if(suffix=="png"||suffix=="jpg"
        ||suffix=="bmp"||suffix=="ppm"
        ||suffix=="xbm"||suffix=="xpm")
        {
            QString notice=QString("save path : %1").arg(path);
            emit updateCanvasNotice(notice);
            curImage.save(path);
        }
    else
    {
        bool isSupported=false;
        std::vector<ImgFormat> supportFormats=querySupportFormats();
        for(int i=0;i<supportFormats.size();i++)
        {
            QString format=QString::fromStdString(mapFormatToString(supportFormats[i]));
            LOGI("compare %s and %s",suffix.toStdString().c_str(),format.toStdString().c_str());
            if(suffix.compare(format,Qt::CaseInsensitive))
            {
                isSupported=true;
                break;
            }
        }
        if(isSupported)
        {
            QString format=QString::fromStdString(mapFormatToString(imageFormat));
            if(format==suffix)
            {
                unsigned int srcSize=caculateImageSize(imageWidth,imageHeight,imageFormat);
                unsigned char* srcImage=(unsigned char*)malloc(srcSize);
                readFileToMem(imagefile.toStdString().c_str(),srcSize,srcImage);
                readMemToFile(path.toStdString().c_str(),srcSize,srcImage);
            }
            else
            {
                ImgFormat dstFormat=(ImgFormat)mapStringToFormat(suffix.toStdString());
                ImgFormat srcFormat=IMAGE_FORMAT_RGBA;
                QImage::Format imgFmt=curImage.format();
                if(imgFmt==QImage::Format_RGB888)
                    srcFormat==IMAGE_FORMAT_RGB24;
                else if(imgFmt==QImage::Format_RGBA8888||
                imgFmt==QImage::Format_RGBA8888_Premultiplied||
                imgFmt==QImage::Format_RGBX8888||
                imgFmt==QImage::Format_RGB32||
                imgFmt==QImage::Format_ARGB32||
                imgFmt==QImage::Format_ARGB32_Premultiplied
                )
                    srcFormat==IMAGE_FORMAT_RGBA;
                else
                {
                    LOGE("err current image format %d ",imgFmt);
                    return ;
                }
                ImageHander ihander((ImgFormat)srcFormat);
                ProcessParamsBuffer pparms;
                memset(&pparms,0,sizeof(ProcessParamsBuffer));
                pparms.processType=IMAGE_PROCESS_TRANFER;
                pparms.transBuffer.srcFormat=(ImgFormat)IMAGE_FORMAT_RGBA;
                pparms.transBuffer.width=imageWidth;
                pparms.transBuffer.height=imageHeight;
                pparms.transBuffer.dstFormat=dstFormat;
                pparms.transBuffer.srcData=(uchar*)curImage.bits();
                unsigned int dstSize=caculateImageSize(imageWidth,imageHeight,dstFormat);
                unsigned char* imagePtr=(unsigned char*)malloc(dstSize);
                pparms.transBuffer.dstData=imagePtr;
                ihander.ProcessImage(pparms);
                readMemToFile(path.toStdString().c_str(),dstSize,imagePtr);
                if(imagePtr)
                    free(imagePtr);
            }
        }
        else
        {
            QString notice=QString("path subfix wrong : %1").arg(suffix);
            emit updateCanvasNotice(notice);
        }
    }
}
int ImageCanvas::checkImageSize()
{
   int size=caculateImageSize(imageWidth,imageHeight,imageFormat);
   QFile file(imagefile);
   if(file.exists()==false)
       return  -1;
   if(size!=file.size())
   {
        QString notice;
        notice.asprintf("image size %lld not match caculate size %d in bytes",file.size(),size);
        qDebug()<<notice;
//        QString warningStr=QString("image size (%1,%2) is not match !").arg(imageWidth,imageHeight);
//        QMessageBox::warning(this,tr("warning"),tr(warningStr.toStdString().c_str()));
       return -1;
   }
   return 0;
}
void ImageCanvas::updateImagePath(QString path)
{
    if(path.isEmpty())
        return;
    if(imagefile.compare(path)!=0)
    {
        update();
        imagefile=path;
        QString notice=QString("update image path: %1").arg(imagefile);
        emit updateCanvasNotice(notice);
    }
}
void ImageCanvas::clearImagePath(QString path)
{
    imagefile="";
    update();
}
void ImageCanvas::updateImageWidth(int width)
{
    if(width==0)
        return;
    if(imageWidth!=width)
    {
        update();
        imageWidth=width;
        QString notice=QString("update image width , height and format is (%1,%2,%3)").arg(imageWidth).arg(imageHeight).arg(QString::fromStdString(mapFormatToString(imageFormat)));
        emit updateCanvasNotice(notice);
    }
}
void ImageCanvas::updateImageHeight(int height)
{
    if(height==0)
        return;
    if(imageHeight!=height)
    {
        update();
        imageHeight=height;
        QString notice=QString("update image width , height and format is (%1,%2,%3)").arg(imageWidth).arg(imageHeight).arg(QString::fromStdString(mapFormatToString(imageFormat)));
        emit updateCanvasNotice(notice);
    }
}
void ImageCanvas::updateImageFormat(int format)
{
    if(imageFormat!=format)
    {
        update();
        imageFormat=format;
    }
    QString notice=QString("current image width , height and format is (%1,%2,%3)").arg(imageWidth).arg(imageHeight).arg(QString::fromStdString(mapFormatToString(imageFormat)));
    emit updateCanvasNotice(notice);
}
void ImageCanvas::updateCanvasScale(float scaleFactor)
{
    if(scaleFactor!=1.0)
    {
        this->scaleFactor=scaleFactor;
        update();
    }
    QString notice=QString("current image scale factor is %1").arg(scaleFactor);
    emit updateCanvasNotice(notice);
}
