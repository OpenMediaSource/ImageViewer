#ifndef IMAGECANVAS_H
#define IMAGECANVAS_H

#include <QPainter>
#include <QImage>
#include <QSharedPointer>
#include <QWidget>
#include <QLayout>
#include <QSharedPointer>
#include <QMessageBox>
#include <QDebug>
#include <QByteArray>
#include <QFile>
#include <QSize>
#include <QDataStream>
#include <QFileInfo>

class ImageCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit ImageCanvas(QWidget *parent = nullptr);
    ~ImageCanvas();

public slots:
    void updateImagePath(const QString imagePath);
    void clearImagePath(QString path);
    void updateImageWidth(int width);
    void updateImageHeight(int height);
    void updateImageFormat(int format);
    void saveImagePath(QString path);
    void updateCanvasScale(float scaleFactor);
signals:
    void updateCanvasNotice(QString notice);
    void hideInputWindow();
    void showInputWindow();
    void freshImageWidth(int width);
    void freshImageHeight(int height);
    void freshImageFormat(int format);
protected:
    void paintEvent(QPaintEvent *) override;
private:
    void drawCanvas();
    void clearCanvas();
    void drawRGBCanvas(QPainter& painter,QRect& rect);
    void drawYUVCanvas(QPainter& painter,QRect& rect);
    void drawRAWCanvas(QPainter& painter,QRect& rect);
    void drawNormalCanvas(QPainter& painter);
    void freshCanvasScale(float scaleFactor);

    QRect chooseBestRect();
    int checkImageSize();
    QString imagefile;
    QImage curImage;
    //image resolution
    int imageWidth;
    int imageHeight;
    //image format
    int imageFormat;
    float scaleFactor;
    QSharedPointer<char> srcSharePtr;
    QSharedPointer<char> dstSharePtr;
};

#endif // IMAGECANVAS_H
