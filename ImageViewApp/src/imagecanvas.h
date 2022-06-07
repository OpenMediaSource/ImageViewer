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
    void addImage(const QString imagePath);
    void setShowMode(int mode);
    void setImageWidth(int width);
    void setImageHeight(int height);
    void setImageFormat(int height);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void chooseBestRect(QRect& rect,QImage& image);  //image file name vector
    QVector<QString> imageFileVector;
    //image resolution
    int imageWidth;
    int imageHeight;
    //image format
    int imageFormat;
    //show image mode : 0 for single show,i for mutiple image show
    int showMode;
};

#endif // IMAGECANVAS_H
