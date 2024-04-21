#ifndef IMAGEITEM_H
#define IMAGEITEM_H
#include <QImage>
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
    void clearImagePath(QString path);
    void updateImageWidth(int width);
    void updateImageHeight(int height);
    void updateImageFormat(int format);
    void saveImagePath(QString path);
protected:
    // void paintEvent(QPaintEvent *) override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
private:
    void transferCanvas();
    void transferRGBCanvas();
    void transferYUVCanvas();
    void transferRAWCanvas();
    void transferNormalCanvas();
private:
    int checkImageSize();
    QString imagefile;
    QImage curImage;
    //image resolution
    int imageWidth;
    int imageHeight;
    //image format
    int imageFormat;
    QSharedPointer<char> srcSharePtr;
    QSharedPointer<char> dstSharePtr;
    
};

#endif // ImageItem_H
