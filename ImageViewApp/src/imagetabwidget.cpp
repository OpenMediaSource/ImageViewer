#include <QWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include "imagetabwidget.h"
#include "ui_imagetabwidget.h"


ImageTabWidget::ImageTabWidget(QWidget *parent = nullptr):QTabWidget(parent), ui(new Ui::ImageTabWidget)
{
    // 初始化UI
    // setupUi();
    ui->setupUi(this);
}
void ImageTabWidget::setupUi()
{
    // imgCanvas = new ImageCanvas();
    // addTab(imgCanvas, tr("Image"));
    // QWidget *newPage = new QWidget;
    // newPage->setLayout(new QVBoxLayout);
    // QLabel *label = new QLabel(QString("tab page %1").arg(count() + 1), newPage);
    // QString title = QString("Tab %1").arg(count() + 1);
    // addTab(newPage, title);
}