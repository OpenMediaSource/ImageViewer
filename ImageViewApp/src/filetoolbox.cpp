#include "filetoolbox.h"
#include "imageutils.h"
#include "ui_filetoolbox.h"
#include <QStyledItemDelegate>

FileToolBox ::FileToolBox(QWidget *parent) : QWidget(parent), ui(new Ui::FileToolBox)
{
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
    // if (count() > 0) {
    //     removeItem(currentIndex());
    // } else {
    //     QMessageBox::warning(this, tr("warning"), tr("No Page Can Be Removed"));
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