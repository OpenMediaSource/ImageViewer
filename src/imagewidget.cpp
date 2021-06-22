#include "imagewidget.h"

ImageWidget::ImageWidget(QWidget *parent) : QWidget(parent)
{
    imageFileVector.clear();
    showMode=0;
}
ImageWidget::~ImageWidget()
{

}

void ImageWidget::paintEvent(QPaintEvent* event)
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
    // 指定要绘制的图片（将图片路径替换为有效的图片路径）
    for(int i=0;i<imageFileVector.size();i++)
    {
#if 0
        QFileInfo fileinfo = QFileInfo(imageFileVector[i]);
        //文件名
        QString file_name = fileinfo.fileName();
        //文件后缀
        QString file_suffix = fileinfo.suffix();
        //绝对路径
        QString file_path = fileinfo.absolutePath();
#endif
        painter.drawPixmap(rect(),QPixmap(imageFileVector[i]));
    }
}

void ImageWidget::addImage(const QString imagePath)
{
    if(showMode==0)
    {
        imageFileVector.clear();
    }
    imageFileVector.push_back(imagePath);
}
void ImageWidget::setShowMode(int mode)
{
    showMode=mode;
}
