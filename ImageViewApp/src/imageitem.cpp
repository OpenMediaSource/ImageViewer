#include <QImage>
#include <QDebug>
#include <QByteArray>
#include <QFile>
#include <QSize>
#include <QFileInfo>
#include <QPainter>
#include <QGraphicsScene>
#include "imageitem.h"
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
ImageItem::ImageItem(QWidget *parent)
    : QGraphicsPixmapItem()
{
    imagefile = "";
    imageWidth = 640;
    imageHeight = 480;
    imageFormat = IMAGE_FORMAT_PNG;
}
ImageItem::~ImageItem()
{
}
void ImageItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    // 启用抗锯齿(反走样)
    painter->setRenderHint(QPainter::Antialiasing, true);
    // 创建画刷
    QBrush brush(QColor(255, 255, 255), Qt::Dense4Pattern);
    // 使用画刷
    painter->setBrush(brush);
    transferCanvas(painter);
    // QRect rect = curImage.rect();
    // painter->drawPixmap(-rect.width()/ 2, -rect.height() / 2, QPixmap::fromImage(curImage));
    // painter->drawImage(rect, image);
}
void ImageItem::transferCanvas(QPainter *painter)
{
    if (imagefile.isEmpty())
    {
        QColor color(Qt::blue); // 背景颜色
        curImage = QImage(imageWidth, imageHeight, QImage::Format_ARGB32);
        curImage.fill(color);
        // painter->drawPixmap(-rect.width()/ 2, -rect.height() / 2, QPixmap::fromImage(curImage));
        painter->drawImage(curImage.rect(), curImage);
    }
    else
    {
        if (isNormalFormat((ImgFormat)imageFormat))
        {
            transferNormalCanvas(painter);
        }
        else
        {
            if (checkImageSize() == 0)
            {
                // QRect rect = chooseBestRect();
                QRect rect = {};
                if (isRGBFormat((ImgFormat)imageFormat))
                    transferRGBCanvas(painter);
                else if (isYUVFormat((ImgFormat)imageFormat))
                    transferYUVCanvas(painter);
                else if (isRAWFormat((ImgFormat)imageFormat))
                    transferRAWCanvas(painter);
            }
        }
    }
}
void ImageItem::transferRGBCanvas(QPainter *painter)
{
    QSize iSize(imageWidth, imageHeight);
    QFile file(imagefile);
    file.open(QIODevice::ReadOnly);
    QByteArray srcByte = file.readAll();
    file.close();
    QImage image;
    unsigned char *imagePtr = NULL;
    if (imageFormat == IMAGE_FORMAT_RGBA)
        image = QImage((uchar *)srcByte.data(), imageWidth, imageHeight, QImage::Format_RGBA8888);
    else if (imageFormat == IMAGE_FORMAT_RGBX)
        image = QImage((uchar *)srcByte.data(), imageWidth, imageHeight, QImage::Format_RGBX8888);
    else if (imageFormat == IMAGE_FORMAT_RGB24)
        image = QImage((uchar *)srcByte.data(), imageWidth, imageHeight, QImage::Format_RGB888);
    else
    {
        ImageHander ihander;
        ProcessParamsBuffer pparms;
        memset(&pparms, 0, sizeof(ProcessParamsBuffer));
        pparms.processType = IMAGE_PROCESS_TRANFER;
        pparms.transBuffer.srcFormat = (ImgFormat)imageFormat;
        pparms.transBuffer.width = imageWidth;
        pparms.transBuffer.height = imageHeight;
        pparms.transBuffer.dstFormat = IMAGE_FORMAT_RGBA;
        pparms.transBuffer.srcData = (uchar *)srcByte.data();
        unsigned int dstSize = caculateImageSize(imageWidth, imageHeight, IMAGE_FORMAT_RGBA);
        unsigned char *imagePtr = (unsigned char *)malloc(dstSize);
        pparms.transBuffer.dstData = imagePtr;
        ihander.ProcessImage(pparms);
        image = QImage(imagePtr, imageWidth, imageHeight, QImage::Format_RGBA8888);
    }
    // QString notice;
    // notice.asprintf("draw rgb rect (%d,%d,%d,%d)", rect.left(), rect.top(), rect.right(), rect.bottom());
    // qDebug() << notice;
    curImage = image;
    painter->drawImage(curImage.rect(), image);
    if (imagePtr)
        free(imagePtr);
}
void ImageItem::transferYUVCanvas(QPainter *painter)
{
    qDebug() << "start transfer yuv file ";
    ImageHander ihander;
    ProcessParamsBuffer pparms;
    memset(&pparms, 0, sizeof(ProcessParamsBuffer));
    pparms.processType = IMAGE_PROCESS_TRANFER;
    pparms.transBuffer.srcFormat = (ImgFormat)imageFormat;
    pparms.transBuffer.width = imageWidth;
    pparms.transBuffer.height = imageHeight;
    pparms.transBuffer.dstFormat = IMAGE_FORMAT_RGBA;
    unsigned int srcSize = caculateImageSize(imageWidth, imageHeight, imageFormat);
    unsigned char *srcImage = (unsigned char *)malloc(srcSize);
    readFileToMem(imagefile.toStdString().c_str(), srcSize, srcImage);
    pparms.transBuffer.srcData = srcImage;
    unsigned int dstSize = caculateImageSize(imageWidth, imageHeight, IMAGE_FORMAT_RGBA);
    unsigned char *dstImage = (unsigned char *)malloc(dstSize);
    pparms.transBuffer.dstData = dstImage;
    ihander.ProcessImage(pparms);
    QImage image(dstImage, imageWidth, imageHeight, QImage::Format_RGBA8888);
    // QString notice;
    // notice.asprintf("transfer yuv rect (%d,%d,%d,%d)", rect.left(), rect.top(), rect.right(), rect.bottom());
    // qDebug() << notice;
    curImage = image;
    painter->drawImage(curImage.rect(), curImage);
    free(srcImage);
    free(dstImage);
}

void ImageItem::transferRAWCanvas(QPainter *painter)
{
    qDebug() << "start transfer yuv file ";
    ImageHander ihander;
    ProcessParamsBuffer pparms;
    memset(&pparms, 0, sizeof(ProcessParamsBuffer));
    pparms.processType = IMAGE_PROCESS_TRANFER;
    pparms.transBuffer.srcFormat = (ImgFormat)imageFormat;
    pparms.transBuffer.width = imageWidth;
    pparms.transBuffer.height = imageHeight;
    pparms.transBuffer.dstFormat = IMAGE_FORMAT_RGBA;
    unsigned int srcSize = caculateImageSize(imageWidth, imageHeight, imageFormat);
    unsigned char *srcImage = (unsigned char *)malloc(srcSize);
    readFileToMem(imagefile.toStdString().c_str(), srcSize, srcImage);
    pparms.transBuffer.srcData = srcImage;
    unsigned int dstSize = caculateImageSize(imageWidth, imageHeight, IMAGE_FORMAT_RGBA);
    unsigned char *dstImage = (unsigned char *)malloc(dstSize);
    pparms.transBuffer.dstData = dstImage;
    ihander.ProcessImage(pparms);
    QImage image(dstImage, imageWidth, imageHeight, QImage::Format_RGBA8888);
    // QString notice;
    // notice.asprintf("draw RAW rect (%d,%d,%d,%d)", rect.left(), rect.top(), rect.right(), rect.bottom());
    // qDebug() << notice;
    curImage = image;
    // painter.drawImage(rect, image);
    painter->drawImage(curImage.rect(), curImage);
    free(srcImage);
    free(dstImage);
}
void ImageItem::transferNormalCanvas(QPainter *painter)
{
    QImage image(imagefile);
    if (image.width())
        imageWidth = image.width();
    if (image.height())
        imageHeight = image.height();
    curImage = image;
    painter->drawImage(curImage.rect(), curImage);
}
void ImageItem::saveImagePath(QString path)
{
    int dotIndex = path.lastIndexOf(".");
    QString suffix = "";
    if (dotIndex != -1)
    {
        suffix = path.right(path.length() - dotIndex - 1);
    }
    if (suffix == "png" || suffix == "jpg" || suffix == "bmp" || suffix == "ppm" || suffix == "xbm" || suffix == "xpm" || suffix == "ico")
    {
        // QString notice=QString("save path : %1").arg(path);
        // emit updateCanvasNotice(notice);
        curImage.save(path);
    }
    else
    {
        bool isSupported = false;
        std::vector<ImgFormat> supportFormats = querySupportFormats();
        for (int i = 0; i < supportFormats.size(); i++)
        {
            QString format = QString::fromStdString(mapFormatToString(supportFormats[i]));
            LOGI("compare %s and %s", suffix.toStdString().c_str(), format.toStdString().c_str());
            if (suffix.compare(format, Qt::CaseInsensitive))
            {
                isSupported = true;
                break;
            }
        }
        if (isSupported)
        {
            QString format = QString::fromStdString(mapFormatToString(imageFormat));
            if (format == suffix)
            {
                unsigned int srcSize = caculateImageSize(imageWidth, imageHeight, imageFormat);
                unsigned char *srcImage = (unsigned char *)malloc(srcSize);
                readFileToMem(imagefile.toStdString().c_str(), srcSize, srcImage);
                writeMemToFile(path.toStdString().c_str(), srcSize, srcImage);
            }
            else
            {
                ImgFormat dstFormat = (ImgFormat)mapStringToFormat(suffix.toStdString());
                ImgFormat srcFormat = IMAGE_FORMAT_RGBA;
                QImage::Format imgFmt = curImage.format();
                if (imgFmt == QImage::Format_RGB888)
                    srcFormat == IMAGE_FORMAT_RGB24;
                else if (imgFmt == QImage::Format_RGBA8888 ||
                         imgFmt == QImage::Format_RGBA8888_Premultiplied ||
                         imgFmt == QImage::Format_RGBX8888 ||
                         imgFmt == QImage::Format_RGB32 ||
                         imgFmt == QImage::Format_ARGB32 ||
                         imgFmt == QImage::Format_ARGB32_Premultiplied)
                    srcFormat == IMAGE_FORMAT_RGBA;
                else
                {
                    LOGE("err current image format %d ", imgFmt);
                    return;
                }
                ImageHander ihander;
                ProcessParamsBuffer pparms;
                memset(&pparms, 0, sizeof(ProcessParamsBuffer));
                pparms.processType = IMAGE_PROCESS_TRANFER;
                pparms.transBuffer.srcFormat = (ImgFormat)IMAGE_FORMAT_RGBA;
                pparms.transBuffer.width = imageWidth;
                pparms.transBuffer.height = imageHeight;
                pparms.transBuffer.dstFormat = dstFormat;
                pparms.transBuffer.srcData = (uchar *)curImage.bits();
                unsigned int dstSize = caculateImageSize(imageWidth, imageHeight, dstFormat);
                unsigned char *imagePtr = (unsigned char *)malloc(dstSize);
                pparms.transBuffer.dstData = imagePtr;
                ihander.ProcessImage(pparms);
                writeMemToFile(path.toStdString().c_str(), dstSize, imagePtr);
                if (imagePtr)
                    free(imagePtr);
            }
        }
        else
        {
            // QString notice=QString("path subfix wrong : %1").arg(suffix);
            // emit updateCanvasNotice(notice);
        }
    }
}
int ImageItem::checkImageSize()
{
    int size = caculateImageSize(imageWidth, imageHeight, imageFormat);
    QFile file(imagefile);
    if (file.exists() == false)
        return -1;
    if (size != file.size())
    {
        QString notice;
        notice.asprintf("image size %lld not match caculate size %d in bytes", file.size(), size);
        qDebug() << notice;
        //        QString warningStr=QString("image size (%1,%2) is not match !").arg(imageWidth,imageHeight);
        //        QMessageBox::warning(this,tr("warning"),tr(warningStr.toStdString().c_str()));
        return -1;
    }
    return 0;
}
void ImageItem::updateImagePath(QString path)
{
    if (path.isEmpty())
    {
        clearImagePath();
        return;
    }
    if (imagefile.compare(path) != 0)
    {
        imagefile = path;
        // setPixmap(QPixmap::fromImage(curImage));
        update();
    }
}
void ImageItem::clearImagePath()
{
    imagefile = "";
    // transferCanvas();
    // setPixmap(QPixmap::fromImage(curImage));
    update();
}
void ImageItem::updateImageWidth(int width)
{
    if (width == 0)
        return;
    if (imageWidth != width)
    {
        // transferCanvas();
        // setPixmap(QPixmap::fromImage(curImage));
        imageWidth = width;
        update();
    }
}
void ImageItem::updateImageHeight(int height)
{
    if (height == 0)
        return;
    if (imageHeight != height)
    {
        // transferCanvas();
        // setPixmap(QPixmap::fromImage(curImage));
        imageHeight = height;
        update();
    }
}
void ImageItem::updateImageFormat(int format)
{
    if (imageFormat != format)
    {
        imageFormat = format;
        // transferCanvas();
        // setPixmap(QPixmap::fromImage(curImage));
        update();
    }
}
