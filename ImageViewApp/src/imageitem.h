#ifndef IMAGEITEM_H
#define IMAGEITEM_H
#include <QImage>
#include <QWidget>
#include <QSharedPointer>
#include <QGraphicsPixmapItem>

class ImageItem : public QObject,public QGraphicsPixmapItem
{
    Q_OBJECT
public:
    explicit ImageItem(QWidget *parent = nullptr);
    ~ImageItem();
    int getImageWidth(){return imageWidth;};
    int getImageHeight(){return imageHeight;};
    int getImageFormat(){return imageFormat;};
    QString getImagePath(){return imagefile;};
public slots:
    void updateImagePath(const QString imagePath);
    void clearImagePath();
    void updateImageWidth(int width);
    void updateImageHeight(int height);
    void updateImageFormat(int format);
    void saveImagePath(QString path);
protected:
    // void paintEvent(QPaintEvent *) override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
private:
    void transferCanvas(QPainter *painter);
    void transferRGBCanvas(QPainter *painter);
    void transferYUVCanvas(QPainter *painter);
    void transferRAWCanvas(QPainter *painter);
    void transferNormalCanvas(QPainter *painter);
private:
    int checkImageSize();
    QString imagefile;
    QImage curImage;
    //image resolution
    int imageWidth;
    int imageHeight;
    //image format
    int imageFormat;
};

#endif // ImageItem_H
