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
#include "imageview.h"
#include "imagehander.h"
#include "imageutils.h"
#if 0
QImage supported foramat
BMP	Windows Bitmap	Read / write
GIF	Graphic Interchange Format(optional)	Read
JPG	Joint Photographic Experts Group	Read / write
JPEG	Joint Photographic Experts Group	Read / write
PNG	Portable Network Graphics	Read / write
PBM	Portable Bitmap	Read
PGM	Portable Graymap	Read
PPM	Portable Pixmap	Read / write
XBM	X11 Bitmap	Read / write
XPM	X11 Pixmap	Read / write
#endif
ImageView::ImageView(QWidget * parent)
	: QGraphicsView(parent),
	m_translateButton(Qt::LeftButton),
	m_scale(1.0),
	m_zoomDelta(0.01),
	m_translateSpeed(1.0),
	m_bMouseTranslate(false),
	imageItem(NULL)
{
	setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	setCursor(Qt::PointingHandCursor);
	setRenderHint(QPainter::Antialiasing);
	setSceneRect(INT_MIN / 2, INT_MIN / 2, INT_MAX, INT_MAX);
	centerOn(0, 0);
	// int wWidth=width();
	// int wHeight=height();
	m_GraphScene = new QGraphicsScene(this);
	setScene(m_GraphScene);
	show();
}
ImageView::~ImageView()
{
}
void ImageView::updateImagePath(QString path)
{
	QString notice = QString("update image path: %1").arg(path);
	emit updateCanvasNotice(notice);
	if (imageItem)
	{
		m_GraphScene->removeItem(imageItem);
		imageItem = NULL;
	}
	imageItem = new ImageItem(this);
	imageItem->updateImagePath(path);
	imageItem->setAcceptHoverEvents(true);
	m_GraphScene->addItem(imageItem);
	QFileInfo fileinfo = QFileInfo(path);
#if 0
	QString file_name = fileinfo.fileName();
	QString file_path = fileinfo.absolutePath();
#endif
	QString file_suffix = fileinfo.suffix();
	if (file_suffix.contains("png", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_PNG;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	else if (file_suffix.contains("jpg", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_JPEG;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	else if (file_suffix.contains("jpeg", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_JPEG;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	else if (file_suffix.contains("gif", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_GIF;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	else if (file_suffix.contains("ppm", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_PPM;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	else if (file_suffix.contains("pbm", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_PBM;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	else if (file_suffix.contains("xbm", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_XBM;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	else if (file_suffix.contains("xpm", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_XPM;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	else if (file_suffix.contains("pgm", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_PGM;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	else if (file_suffix.contains("bmp", Qt::CaseInsensitive))
	{
		int format = IMAGE_FORMAT_BMP;
		emit freshImageFormat(format);
		int width = imageItem->getImageWidth();
		int height = imageItem->getImageHeight();
		emit freshImageWidth(width);
		emit freshImageHeight(height);
	}
	update();
}
void ImageView::clearImagePath(QString path)
{
	updateImagePath("");
	qDebug() << "remove image item";
}
void ImageView::updateImageWidth(int width)
{
	QString notice = QString("update image width is (%1)").arg(width);
	emit updateCanvasNotice(notice);
	imageItem->updateImageWidth(width);
}
void ImageView::updateImageHeight(int height)
{
	QString notice = QString("update image height is (%1)").arg(height);
	emit updateCanvasNotice(notice);
	imageItem->updateImageHeight(height);
}
void ImageView::updateImageFormat(int format)
{
	QString notice = QString("current image format is (%1)").arg(QString::fromStdString(mapFormatToString(format)));
	emit updateCanvasNotice(notice);
	imageItem->updateImageFormat(format);
}
void ImageView::saveImagePath(QString path)
{
	if (path.isEmpty() == false)
		imageItem->saveImagePath(path);
}

#define VIEW_CENTER viewport()->rect().center()
#define VIEW_WIDTH  viewport()->rect().width()
#define VIEW_HEIGHT viewport()->rect().height()

void ImageView::setTranslateSpeed(qreal speed)
{
	Q_ASSERT_X(speed >= 0.0 && speed <= 2.0,
		"ImageView::setTranslateSpeed", "Speed should be in range [0.0, 2.0].");
	m_translateSpeed = speed;
}

qreal ImageView::translateSpeed() const
{
	return m_translateSpeed;
}

void ImageView::setZoomDelta(qreal delta)
{
	Q_ASSERT_X(delta >= 0.0 && delta <= 1.0,
		"ImageView::setZoomDelta", "Delta should be in range [0.0, 1.0].");
	m_zoomDelta = delta;
}

qreal ImageView::zoomDelta() const
{
	return m_zoomDelta;
}

void ImageView::keyPressEvent(QKeyEvent* event)
{
	switch (event->key()) {
	case Qt::Key_Up:
		translate(QPointF(0, -2));  // move up
		break;
	case Qt::Key_Down:
		translate(QPointF(0, 2));  // move down
		break;
	case Qt::Key_Left:
		translate(QPointF(-2, 0));  // move left
		break;
	case Qt::Key_Right:
		translate(QPointF(2, 0));  // move right
		break;
	case Qt::Key_Plus:  // zoom up
		zoom(1 + m_zoomDelta);
		break;
	case Qt::Key_Minus:  // zoom down
		zoom(1 - m_zoomDelta);
		break;
	case Qt::Key_Space:  // rotate reverse
		rotate(-5);
		break;
	case Qt::Key_Enter:  //  rotate inverse
	case Qt::Key_Return:
		rotate(5);
		break;
	default:
		QGraphicsView::keyPressEvent(event);
	}
}

void ImageView::mouseMoveEvent(QMouseEvent* event)
{
	if (m_bMouseTranslate) {
		QPointF mouseDelta = mapToScene(event->pos()) - mapToScene(m_lastMousePos);
		translate(mouseDelta);
	}
	// QString notice=QString("mouseMoveEvent in ImageView");
	// emit updateCanvasNotice(notice);
	m_lastMousePos = event->pos();

	QGraphicsView::mouseMoveEvent(event);
}

void ImageView::mousePressEvent(QMouseEvent* event)
{
	if (event->button() == m_translateButton) {
		QPointF point = mapToScene(event->pos());
		if (scene()->itemAt(point, transform()) == NULL) {
			m_bMouseTranslate = true;
			m_lastMousePos = event->pos();
			QString notice = QString("mousePressEvent in ImageView");
			emit updateCanvasNotice(notice);
		}
	}
	QGraphicsView::mousePressEvent(event);
}
void ImageView::mouseReleaseEvent(QMouseEvent* event)
{
	if (event->button() == m_translateButton)
		m_bMouseTranslate = false;
	QString notice = QString("mouseReleaseEvent in ImageView");
	emit updateCanvasNotice(notice);
	QGraphicsView::mouseReleaseEvent(event);
}
void ImageView::wheelEvent(QWheelEvent* event)
{
	QPoint scrollAmount = event->angleDelta();
	scrollAmount.y() > 0 ? zoom(1 + m_zoomDelta) : zoom(1 - m_zoomDelta);
}
bool ImageView::event(QEvent* event)
{
	if (event->type() == QEvent::MouseMove) {
		QMouseEvent* mouseEvent = static_cast<QMouseEvent*>(event);
		mouseMoveEvent(mouseEvent);
		return true;
	}
	return QWidget::event(event);
}
void ImageView::zoom(float scaleFactor)
{
	// qreal factor = transform().scale(scaleFactor, scaleFactor).mapRect(QRectF(0, 0, 1, 1)).width();
	// if (factor < 0.07 || factor > 100)
	//     return;

	scale(scaleFactor, scaleFactor);
	m_scale *= scaleFactor;
}

void ImageView::translate(QPointF delta)
{
	delta *= m_scale;
	delta *= m_translateSpeed;
	setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
	QPoint newCenter(VIEW_WIDTH / 2 - delta.x(), VIEW_HEIGHT / 2 - delta.y());
	centerOn(mapToScene(newCenter));
	setTransformationAnchor(QGraphicsView::AnchorViewCenter);
}
