#include <QImage>
#include <QMessageBox>
#include <QDebug>
#include <QByteArray>
#include <QFile>
#include <QSize>
#include <QFileInfo>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QKeyEvent>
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
ImageCanvas::ImageCanvas(QWidget *parent)
    : QGraphicsView(parent),
      m_translateButton(Qt::LeftButton),
      m_scale(1.0),
      m_zoomDelta(0.1),
      m_translateSpeed(1.0),
      m_bMouseTranslate(false)
{
    imagefile="";
    imageWidth=640;
    imageHeight=480;
    imageFormat=IMAGE_FORMAT_PNG;
    // 去掉滚动条
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setCursor(Qt::PointingHandCursor);
    setRenderHint(QPainter::Antialiasing);
 
    setSceneRect(INT_MIN/2, INT_MIN/2, INT_MAX, INT_MAX);
    centerOn(0, 0);
    int wWidth=width();
    int wHeight=height();
    QColor color(Qt::blue); // 背景颜色
    curImage=QImage(wWidth, wHeight, QImage::Format_ARGB32);
    curImage.fill(color);
    QGraphicsPixmapItem* m_GraphPixItem = new QGraphicsPixmapItem(QPixmap::fromImage(curImage));//有几率会崩 oeGraphicsPixmapItem
    m_GraphPixItem->setAcceptHoverEvents(true);//为图元QGraphicsPixmapItem设置鼠标不点击也捕捉鼠标移动事件
    QGraphicsScene* m_GraphScene = new QGraphicsScene;
    m_GraphScene->addItem(m_GraphPixItem);
    setScene(m_GraphScene);
}
ImageCanvas::~ImageCanvas()
{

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
            // QRect rect = chooseBestRect();
            QRect rect={};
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
    // painter.drawImage(rect, image);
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
    // painter.drawImage(rect, image);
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
    // painter.drawImage(rect, image);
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
    // QRect rect=chooseBestRect();
    // painter.drawImage(rect,image);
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
 
#define VIEW_CENTER viewport()->rect().center()
#define VIEW_WIDTH  viewport()->rect().width()
#define VIEW_HEIGHT viewport()->rect().height()
 
// 平移速度
void ImageCanvas::setTranslateSpeed(qreal speed)
{
    // 建议速度范围
    Q_ASSERT_X(speed >= 0.0 && speed <= 2.0,
               "ImageCanvas::setTranslateSpeed", "Speed should be in range [0.0, 2.0].");
    m_translateSpeed = speed;
}
 
qreal ImageCanvas::translateSpeed() const
{
    return m_translateSpeed;
}
 
// 缩放的增量
void ImageCanvas::setZoomDelta(qreal delta)
{
    // 建议增量范围
    Q_ASSERT_X(delta >= 0.0 && delta <= 1.0,
               "ImageCanvas::setZoomDelta", "Delta should be in range [0.0, 1.0].");
    m_zoomDelta = delta;
}
 
qreal ImageCanvas::zoomDelta() const
{
    return m_zoomDelta;
}
 
// 上/下/左/右键向各个方向移动、加/减键进行缩放、空格/回车键旋转
void ImageCanvas::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Up:
        translate(QPointF(0, -2));  // 上移
        break;
    case Qt::Key_Down:
        translate(QPointF(0, 2));  // 下移
        break;
    case Qt::Key_Left:
        translate(QPointF(-2, 0));  // 左移
        break;
    case Qt::Key_Right:
        translate(QPointF(2, 0));  // 右移
        break;
    case Qt::Key_Plus:  // 放大
        zoomIn();
        break;
    case Qt::Key_Minus:  // 缩小
        zoomOut();
        break;
    case Qt::Key_Space:  // 逆时针旋转
        rotate(-5);
        break;
    case Qt::Key_Enter:  // 顺时针旋转
    case Qt::Key_Return:
        rotate(5);
        break;
    default:
        QGraphicsView::keyPressEvent(event);
    }
}
 
// 平移
void ImageCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_bMouseTranslate){
        QPointF mouseDelta = mapToScene(event->pos()) - mapToScene(m_lastMousePos);
        translate(mouseDelta);
    }
 
    m_lastMousePos = event->pos();
 
    QGraphicsView::mouseMoveEvent(event);
}
 
void ImageCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == m_translateButton) {
        // 当光标底下没有 item 时，才能移动
        QPointF point = mapToScene(event->pos());
        if (scene()->itemAt(point, transform()) == NULL)  {
            m_bMouseTranslate = true;
            m_lastMousePos = event->pos();
        }
    }
    QGraphicsView::mousePressEvent(event);
}
void ImageCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == m_translateButton)
        m_bMouseTranslate = false;
    QGraphicsView::mouseReleaseEvent(event);
}
// 放大/缩小
void ImageCanvas::wheelEvent(QWheelEvent *event)
{
    // 滚轮的滚动量
    QPoint scrollAmount = event->angleDelta();
    // 正值表示滚轮远离使用者（放大），负值表示朝向使用者（缩小）
    scrollAmount.y() > 0 ? zoomIn() : zoomOut();
}
// 放大
void ImageCanvas::zoomIn()
{
    zoom(1 + m_zoomDelta);
}
// 缩小
void ImageCanvas::zoomOut()
{
    zoom(1 - m_zoomDelta);
}
// 缩放 - scaleFactor：缩放的比例因子
void ImageCanvas::zoom(float scaleFactor)
{
    // 防止过小或过大
    qreal factor = transform().scale(scaleFactor, scaleFactor).mapRect(QRectF(0, 0, 1, 1)).width();
    if (factor < 0.07 || factor > 100)
        return;
 
    scale(scaleFactor, scaleFactor);
    m_scale *= scaleFactor;
}
 
// 平移
void ImageCanvas::translate(QPointF delta)
{
    // 根据当前 zoom 缩放平移数
    delta *= m_scale;
    delta *= m_translateSpeed;
    // view 根据鼠标下的点作为锚点来定位 scene
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    QPoint newCenter(VIEW_WIDTH / 2 - delta.x(),  VIEW_HEIGHT / 2 - delta.y());
    centerOn(mapToScene(newCenter));
    // scene 在 view 的中心点作为锚点
    setTransformationAnchor(QGraphicsView::AnchorViewCenter);
}