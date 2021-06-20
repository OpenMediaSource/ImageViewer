#include "imagewidget.h"

ImageWidget::ImageWidget(QWidget *parent) : QWidget(parent)
{
    imageFileVector.clear();
}
ImageWidget::~ImageWidget()
{

}

void ImageWidget::paintEvent(QPaintEvent* event)
{

}

void ImageWidget::addImage(const QString imagePath)
{
    imageFileVector.push_back(imagePath);
}
