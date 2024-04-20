#ifndef IMAGECANVAS_H
#define IMAGECANVAS_H
#include <QImage>
#include <QSharedPointer>
#include <QGraphicsView>
#include <QKeyEvent>


class ImageCanvas : public QGraphicsView
{
    Q_OBJECT

public:
    explicit ImageCanvas(QWidget *parent = nullptr);
    ~ImageCanvas();

    // 平移速度
    void setTranslateSpeed(qreal speed);
    qreal translateSpeed() const;
 
    // 缩放的增量
    void setZoomDelta(qreal delta);
    qreal zoomDelta() const;
public slots:
    void updateImagePath(const QString imagePath);
    void clearImagePath(QString path);
    void updateImageWidth(int width);
    void updateImageHeight(int height);
    void updateImageFormat(int format);
    void saveImagePath(QString path);
    void updateCanvasScale(float scaleFactor);
    void zoomIn();  // 放大
    void zoomOut();  // 缩小
    void zoom(float scaleFactor); // 缩放 - scaleFactor：缩放的比例因子
    void translate(QPointF delta);  // 平移
signals:
    void updateCanvasNotice(QString notice);
    void hideInputWindow();
    void showInputWindow();
    void freshImageWidth(int width);
    void freshImageHeight(int height);
    void freshImageFormat(int format);
protected:
    // void paintEvent(QPaintEvent *) override;
private:
    void drawCanvas();
    void clearCanvas();
    void drawRGBCanvas(QPainter& painter,QRect& rect);
    void drawYUVCanvas(QPainter& painter,QRect& rect);
    void drawRAWCanvas(QPainter& painter,QRect& rect);
    void drawNormalCanvas(QPainter& painter);
    void freshCanvasScale(float scaleFactor);
protected:
    // 上/下/左/右键向各个方向移动、加/减键进行缩放、空格/回车键旋转
    void keyPressEvent(QKeyEvent *event) Q_DECL_OVERRIDE;
    // 平移
    void mouseMoveEvent(QMouseEvent *event) Q_DECL_OVERRIDE;
    void mousePressEvent(QMouseEvent *event) Q_DECL_OVERRIDE;
    void mouseReleaseEvent(QMouseEvent *event) Q_DECL_OVERRIDE;
    // 放大/缩小
    void wheelEvent(QWheelEvent *event) Q_DECL_OVERRIDE;
private:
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
    Qt::MouseButton m_translateButton;  // 平移按钮
    qreal m_translateSpeed;  // 平移速度
    qreal m_zoomDelta;  // 缩放的增量
    bool m_bMouseTranslate;  // 平移标识
    QPoint m_lastMousePos;  // 鼠标最后按下的位置
    qreal m_scale;  // 缩放值
};

#endif // IMAGECANVAS_H
