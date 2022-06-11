#ifndef IMAGECANVAS_H
#define IMAGECANVAS_H

#include <QWidget>
#include <QPainter>
#include <QImage>
#include <QFileInfo>
#include <QPair>
#include <QMap>
#include <QWidget>
#include <QSharedPointer>
#include <QByteArray>
#include <QFile>
#include <QSize>
#include <QDataStream>
#include <QFileInfo>
#include <QMessageBox>
#include <qmath.h>
#include <QDebug>
#include "imagehander.h"
#include "imageutils.h"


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
signals:
    void updateCanvasNotice(QString notice);
protected:
    void paintEvent(QPaintEvent *) override;

private:
    void drawCanvas();
    void clearCanvas();
    void drawRGBCanvas(QPainter& painter,QRect& rect);
    void drawYUVCanvas(QPainter& painter,QRect& rect);
    void drawNormalCanvas(QPainter& painter);

    QRect chooseBestRect();
    int checkImageSize();
    QString imagefile;
    //image resolution
    int imageWidth;
    int imageHeight;
    //image format
    int imageFormat;
};

#endif // IMAGECANVAS_H
