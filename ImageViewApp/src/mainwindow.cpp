#include "mainwindow.h"
#include "ui_mainwindow.h"


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    connect(ui->menuFile,SIGNAL(triggered(QAction *)),this,SLOT(fileChanged(QAction *)));
    connect(ui->menuSize,SIGNAL(triggered(QAction *)),this,SLOT(sizeChanged(QAction *)));
    connect(ui->menuFormat,SIGNAL(triggered(QAction *)),this,SLOT(formatChanged(QAction *)));
    connect(ui->menuMode,SIGNAL(triggered(QAction *)),this,SLOT(modeChanged(QAction *)));
    connect(ui->showButton, SIGNAL(clicked()), this, SLOT(showImage()));
    //connect(ui->lineEditWidth, SIGNAL(editingFinished()), this, SLOT(freshMenuSize()));
    //connect(ui->lineEditHeight, SIGNAL(editingFinished()), this, SLOT(freshMenuSize()));
    //connect(ui->lineEditFomat, SIGNAL(editingFinished()), this, SLOT(freshMenuFormat()));
}

MainWindow::~MainWindow()
{
    disconnect(ui->menuFile,0,0,0);
    disconnect(ui->menuSize,0,0,0);
    disconnect(ui->menuFormat,0,0,0);
    disconnect(ui->showButton,0,0,0);
    delete ui;
}

void MainWindow::sizeChanged(QAction *action)
{
    qDebug("this is a sizeChanged test");
    foreach(auto it,ui->menuSize->actions())
    {
        qDebug("this is a sizeChanged setchecked test");
        if(it->isChecked())
            it->setChecked(false);
    }
    action->setChecked(true);
    QString sizeString=action->text();
    QString width,height;
    if(sizeString.contains('X'))
    {
       QStringList list=sizeString.split("X");
       width=list[0];
       height=list[1];
    }
    else if(sizeString.contains('x'))
    {
       QStringList list=sizeString.split("x");
       width=list[0];
       height=list[1];
    }
    ui->lineEditWidth->setText(width);
    ui->lineEditHeight->setText(height);
}
void MainWindow::formatChanged(QAction *action)
{
    qDebug("this is a formatChanged test");
    ui->lineEditFomat->setText(action->text());
}

void MainWindow::fileChanged(QAction * action)
{
    if(action->text()==tr("Open"))
    {
        //打开图片操作
        QString fileName = QFileDialog::getOpenFileName(
                    this, tr("open image file"),
                    "./", tr("All files (*.*);;Image files(*.bmp *.jpg *.pbm *.pgm *.png *.ppm *.xbm *.xpm);;YUV files (*.YUV *.yuv *.YUVA *.yuva);;RGB files (*.rgb *.RGB *.RGBA *.rgba)"));

        if(fileName.isEmpty())
        {
            QMessageBox mesg;
            mesg.warning(this,tr("warning"),tr("open image file failed !"));
            return;
        }
        else
        {
            ui->lineEditPath->setText(fileName);
        }
    }
    else if(action->text()==tr("Close"))
    {

    }
    else if(action->text()==tr("Exit"))
    {
        if (!(QMessageBox::information(this,tr("exit tip"),tr("Do you really want exit ?"),tr("Yes"),tr("No"))))
             {
                   qApp->exit(0);
             }
    }

}
void MainWindow::modeChanged(QAction * action)
{
//    foreach(auto it,ui->menuMode->actions())
//    {
//        if(it->isChecked())
//            it->setChecked(false);
//    }
//    action->setChecked(true);
//    if(action->text()==tr("single-image"))
//        ui->widget->setShowMode(0);
//    else if(action->text()==tr("muti-image"))
//        ui->widget->setShowMode(1);
}
void MainWindow::getImageInfo()
{
//    ui->widget->addImage(ui->lineEditPath->text());
//    ui->widget->setImageWidth(ui->lineEditWidth->text().toInt());
//    ui->widget->setImageHeight(ui->lineEditHeight->text().toInt());
//    if(formatStringMap.contains(ui->lineEditFomat->text()))
//            ui->widget->setImageFormat(formatStringMap.value(ui->lineEditFomat->text()));
//    else {
//        ui->widget->setImageFormat(IMAGE_FORMAT_YUV);
//        ui->lineEditFomat->setText("YUV");
//    }
}
void MainWindow::showImage()
{
    getImageInfo();
    ui->widget->update();
}
void MainWindow::freshMenuSize()
{

}
void MainWindow::freshMenuFormat()
{

}
