#include "filetoolbox.h"
#include "imageutils.h"
#include "ui_filetoolbox.h"
#include <QStyledItemDelegate>

FileToolBox ::FileToolBox(QWidget *parent = nullptr) : QToolBox(parent), ui(new Ui::FileToolBox)
{
    // 初始化UI
    // setupUi();
    ui->setupUi(this);
    loadSupportedFormat();
}

void FileToolBox::freshCanvasWidth(int width)
{
    QString notice = QString("%1").arg(width);
    ui->lineEditW->setText(notice);
}
void FileToolBox::freshCanvasHeight(int height)
{
    QString notice = QString("%1").arg(height);
    ui->lineEditH->setText(notice);
}
void FileToolBox::freshCanvasFormat(int format)
{
    int idx = ui->comboBoxCFormat->findText(QString::fromStdString(mapFormatToString(format)));
    ui->comboBoxCFormat->setCurrentIndex(idx);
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
    ui->lineEditW->setText(notice);
}
void FileToolBox::freshImageHeight(int height)
{
    QString notice = QString("%1").arg(height);
    ui->lineEditH->setText(notice);
}
void FileToolBox::freshImageFormat(int format)
{
    int idx = ui->comboBoxCFormat->findText(QString::fromStdString(mapFormatToString(format)));
    ui->comboBoxCFormat->setCurrentIndex(idx);
}
void FileToolBox::freshFileSize(int bytes)
{
    QString notice = QString("%1").arg(bytes);
    ui->fileSizeEditLine->setText(notice);
}

// void FileToolBox::setupUi()
// {
//     QWidget *filePage = new QWidget();
//     QHBoxLayout *hlayout = new QHBoxLayout(filePage);
//     QLabel *fileSizeLabel = new QLabel(tr("filesize"), filePage);
//     fileSizeEditLine = new QLineEdit(filePage);
//     QString styleSheet = 
//         "QLineEdit {"
//         "  background-color: #FFFFFF;" // 设置背景色为白色
//         "  border: 1px solid #000000;"  // 设置边框，1像素宽，黑色
//         "  border-radius: 4px;"        // 边框圆角
//         "}"
//         "QLineEdit:hover {"          // 鼠标悬停时的样式
//         "  border: 1px solid #0000FF;" // 边框颜色改为蓝色
//         "}"
//         "QLineEdit:focus {"          // 获得焦点时的样式
//         "  border: 2px solid #FF0000;" // 边框宽度变为2像素，颜色变为红色
//         "}";
 
//     fileSizeEditLine->setStyleSheet(styleSheet);
//     hlayout->addWidget(fileSizeLabel);
//     hlayout->addWidget(fileSizeEditLine);
//     // 添加页面到QToolBox，并设置标题
//     addItem(filePage, tr("FILE"));
//     QWidget *imagePage = new QWidget();
//     QGridLayout *gridlayout = new QGridLayout(imagePage);
//     QLabel *imgHeightLable = new QLabel(tr("height"), imagePage);
//     lineEditH = new QLineEdit(imagePage);
//     lineEditH->setStyleSheet(styleSheet);
//     QLabel *imgWidthLable = new QLabel(tr("width"), imagePage);
//     lineEditW = new QLineEdit(imagePage);
//     lineEditW->setStyleSheet(styleSheet);
//     // QString comboxstyleSheet =
//     //     "QComboBox QAbstractItemView {\
//     //     max-height: 200px\
//     //     min-height: 200px;\
//     //     outline: 10px solid;\
//     //     border: 1px solid;\
//     //     color: blue;\
//     //     background-color: white;\
//     //     selection-background-color: yellow;\
//     //     }";
//     QString comboxstyleSheet =
//         "QComboBox QAbstractItemView::item{\
//             height:36px;\
//             color:#666666;\
//             background-color:white;\
//         }\
//         QComboBox QAbstractItemView::item:hover{ \
//             background-color: blue;\
//             color:#ffffff;\
//         }\
//         QComboBox QAbstractItemView::item:selected{\
//             background-color: green;\
//             color:#ffffff;\
//         }";
//     QLabel *imgFormatLable = new QLabel(tr("format"), imagePage);
//     comboBoxCFormat = new QComboBox(imagePage);
//     comboBoxCFormat->setStyleSheet(comboxstyleSheet);
//     comboBoxCFormat->setMaxVisibleItems(10);
//     QStyledItemDelegate* itemDelegate = new QStyledItemDelegate();
//     comboBoxCFormat->setItemDelegate(itemDelegate);
//     loadSupportedFormat();
//     gridlayout->setRowStretch(0,1);
//     gridlayout->setRowStretch(1,5);
//     gridlayout->setRowStretch(2,10);
//     gridlayout->setColumnStretch(0,1);
//     gridlayout->setColumnStretch(1,10);
//     gridlayout->addWidget(imgWidthLable, 0, 0);
//     gridlayout->addWidget(lineEditW, 0, 1);
//     gridlayout->addWidget(imgHeightLable, 1, 0);
//     gridlayout->addWidget(lineEditH, 1, 1);
//     gridlayout->addWidget(imgFormatLable, 2, 0);
//     gridlayout->addWidget(comboBoxCFormat, 2, 1);
//     addItem(imagePage, tr("IMAGE"));
// }
void FileToolBox::loadSupportedFormat()
{
    ui->comboBoxCFormat->clear();
    QStringList options;
    options.clear();
    std::vector<ImgFormat> supportFormats = querySupportFormats();
    for (int i = 0; i < supportFormats.size(); i++)
    {
        options.append(QString::fromStdString(mapFormatToString(supportFormats[i])));
    }
    ui->comboBoxCFormat->addItems(options);
}