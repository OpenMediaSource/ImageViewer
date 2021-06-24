#include "imagewidget.h"
#if 1
 QMap<QString,QImgFmt> ImageWidget::formatStringMap={
    {"PNG",IMAGE_FORMAT_PNG},
    {"JPEG",IMAGE_FORMAT_JPEG},
    {"BMP",IMAGE_FORMAT_BMP},
    {"YUV",IMAGE_FORMAT_YUV},
    {"AYUV",IMAGE_FORMAT_AYUV},
    {"444P",IMAGE_FORMAT_444P},
    {"YV24",IMAGE_FORMAT_YV32},
    {"Y410",IMAGE_FORMAT_Y410},
    {"Y416",IMAGE_FORMAT_Y416},
    {"YUY2(YUYV)",IMAGE_FORMAT_YUY2},
    {"VYUY",IMAGE_FORMAT_VYUY},
    {"YVYU",IMAGE_FORMAT_YVYU},
    {"P208",IMAGE_FORMAT_P208},
    {"422H",IMAGE_FORMAT_422H},
    {"Y210",IMAGE_FORMAT_Y210},
    {"YV16",IMAGE_FORMAT_YV16},
    {"P010",IMAGE_FORMAT_P010},
    {"P016",IMAGE_FORMAT_P016},
    {"NV12",IMAGE_FORMAT_NV12},
    {"NV21",IMAGE_FORMAT_NV21},
    {"YV12(IMC3)",IMAGE_FORMAT_YV12},
    {"I420(IYUV)",IMAGE_FORMAT_I420},
    {"I010",IMAGE_FORMAT_I010},
    {"422V",IMAGE_FORMAT_422V},
    {"NV11",IMAGE_FORMAT_NV11},
    {"411P",IMAGE_FORMAT_411P},
    {"411R",IMAGE_FORMAT_411R}
};
#endif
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
