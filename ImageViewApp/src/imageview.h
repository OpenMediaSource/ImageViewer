#ifndef IMAGEVIEW_H
#define IMAGEVIEW_H
#include <QImage>
#include <QSharedPointer>
#include <QGraphicsView>
#include <QKeyEvent>
#include "imageitem.h"

class ImageView : public QGraphicsView
{
	Q_OBJECT

public:
	explicit ImageView(QWidget* parent = nullptr);
	~ImageView();

	void setTranslateSpeed(qreal speed);
	qreal translateSpeed() const;

	void setZoomDelta(qreal delta);
	qreal zoomDelta() const;
public slots:
	void updateImagePath(const QString imagePath);
	void clearImagePath(QString path);
	void updateImageWidth(int width);
	void updateImageHeight(int height);
	void updateImageFormat(int format);
	void saveImagePath(QString path);
	void zoom(float scaleFactor);
	void translate(QPointF delta);
signals:
	void updateCanvasNotice(QString notice);
	void freshImageWidth(int width);
	void freshImageHeight(int height);
	void freshImageFormat(int format);
protected:
	void keyPressEvent(QKeyEvent* event) Q_DECL_OVERRIDE;
	void mouseMoveEvent(QMouseEvent* event) Q_DECL_OVERRIDE;
	void mousePressEvent(QMouseEvent* event) Q_DECL_OVERRIDE;
	void mouseReleaseEvent(QMouseEvent* event) Q_DECL_OVERRIDE;
	void wheelEvent(QWheelEvent* event) Q_DECL_OVERRIDE;
	bool event(QEvent* event)Q_DECL_OVERRIDE;
private:
	float scaleFactor;
	QSharedPointer<char> srcSharePtr;
	QSharedPointer<char> dstSharePtr;
	Qt::MouseButton m_translateButton;
	qreal m_translateSpeed;
	qreal m_zoomDelta;
	bool m_bMouseTranslate;
	QPoint m_lastMousePos;
	qreal m_scale;
	ImageItem* imageItem;
	QGraphicsScene* m_GraphScene;
};

#endif // IMAGECANVAS_H
