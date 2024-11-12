#include "filetoolbox.h"
#include "imageutils.h"


FileToolBox ::FileToolBox(QWidget *parent = nullptr) : QToolBox(parent)
{
    // 初始化UI
    setupUi();
}

void FileToolBox::freshCanvasWidth(int width)
{
    QString notice = QString("%1").arg(width);
    lineEditW->setText(notice);
}
void FileToolBox::freshCanvasHeight(int height)
{
    QString notice = QString("%1").arg(height);
    lineEditH->setText(notice);
}
void FileToolBox::freshCanvasFormat(int format)
{
    int idx = comboBoxCFormat->findText(QString::fromStdString(mapFormatToString(format)));
    comboBoxCFormat->setCurrentIndex(idx);
}
void FileToolBox::freshImageWidth(int width)
{
    // 检查是否有页面可以移除
    // if (count() > 0) {
    //     // 移除当前选中的页面
    //     removeItem(currentIndex());
    // } else {
    //     QMessageBox::warning(this, tr("警告"), tr("没有页面可以移除！"));
    // }
    QString notice = QString("%1").arg(width);
    lineEditW->setText(notice);
}
void FileToolBox::freshImageHeight(int height)
{
    QString notice = QString("%1").arg(height);
    lineEditH->setText(notice);
}
void FileToolBox::freshImageFormat(int format)
{
    int idx = comboBoxCFormat->findText(QString::fromStdString(mapFormatToString(format)));
    comboBoxCFormat->setCurrentIndex(idx);
}
void FileToolBox::freshFileSize(int bytes)
{
    QString notice = QString("%1").arg(bytes);
    fileSizeEditLine->setText(notice);
}

void FileToolBox::setupUi()
{
    QWidget *filePage = new QWidget();
    QHBoxLayout *hlayout = new QHBoxLayout(filePage);
    QLabel *fileSizeLabel = new QLabel(tr("filesize"), filePage);
    fileSizeEditLine = new QLineEdit(filePage);
    hlayout->addWidget(fileSizeLabel);
    hlayout->addWidget(fileSizeEditLine);
    // 添加页面到QToolBox，并设置标题
    addItem(filePage, tr("FILE"));
    QWidget *imagePage = new QWidget();
    QGridLayout *gridlayout = new QGridLayout(imagePage);
    QLabel *imgHeightLable = new QLabel(tr("height"), imagePage);
    lineEditH = new QLineEdit(imagePage);
    QLabel *imgWidthLable = new QLabel(tr("width"), imagePage);
    lineEditW = new QLineEdit(imagePage);
    QLabel *imgFormatLable = new QLabel(tr("format"), imagePage);
    comboBoxCFormat = new QComboBox(imagePage);
    loadSupportedFormat();
    gridlayout->setRowStretch(1,1);
    gridlayout->setRowStretch(2,2);
    gridlayout->setRowStretch(3,3);
    gridlayout->addWidget(imgWidthLable, 0, 0);
    gridlayout->addWidget(lineEditW, 0, 1);
    gridlayout->addWidget(imgHeightLable, 1, 0);
    gridlayout->addWidget(lineEditH, 1, 1);
    gridlayout->addWidget(imgFormatLable, 2, 0);
    gridlayout->addWidget(comboBoxCFormat, 2, 1);
    addItem(imagePage, tr("IMAGE"));
}
void FileToolBox::loadSupportedFormat()
{
    comboBoxCFormat->clear();
    QStringList options;
    options.clear();
    std::vector<ImgFormat> supportFormats = querySupportFormats();
    for (int i = 0; i < supportFormats.size(); i++)
    {
        options.append(QString::fromStdString(mapFormatToString(supportFormats[i])));
    }
    comboBoxCFormat->addItems(options);
}