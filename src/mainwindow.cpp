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
    connect(ui->showButton, SIGNAL(clicked()), this, SLOT(showImage()));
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
    ui->lineEditSize->setText(action->text());
}
void MainWindow::formatChanged(QAction *action)
{
    qDebug("this is a formatChanged test");
    ui->lineEditFomat->setText(action->text());
}
void MainWindow::showImage()
{
    qDebug("this is a show test");
#if 0
    QImage img(fileName);
    img=img.scaled(ui->label->width(),ui->label->height(),Qt::KeepAspectRatio);//Qt::KeepAspectRatio自适应大小，不变形
    ui->label->setPixmap(QPixmap::fromImage(img));
    if(img.isNull())
    {
        QMessageBox::information(this,"信息","打开文件失败");
    }
    else
    {

    }
#endif
}

void MainWindow::fileChanged(QAction * action)
{
    if(action->text()==tr("Open"))
    {
        //打开图片操作
        QString fileName = QFileDialog::getOpenFileName(
                    this, tr("open image file"),
                    "./", tr("Image files(*.bmp *.jpg *.pbm *.pgm *.png *.ppm *.xbm *.xpm);;All files (*.*)"));

        if(fileName.isEmpty())
        {
            QMessageBox mesg;
            mesg.warning(this,tr("warning"),tr("open image file failed !"));
            return;
        }
        else
        {

        }
    }
    else if(action->text()==tr("Close"))
    {
        //打开图片操作
        QString fileName = QFileDialog::getOpenFileName(
                    this, tr("open image file"),
                    "./", tr("Image files(*.bmp *.jpg *.pbm *.pgm *.png *.ppm *.xbm *.xpm);;All files (*.*)"));

        if(fileName.isEmpty())
        {
            QMessageBox mesg;
            mesg.warning(this,tr("warning"),tr("open image file failed !"));
            return;
        }
        else
        {

        }
    }
    else if(action->text()==tr("Exit"))
    {
<<<<<<< HEAD
        if (!(QMessageBox::information(this,tr("exit tip"),tr("Do you really want exit ?"),tr("Yes"),tr("No"))))
             {
                   qApp->exit(0);
             }
=======

>>>>>>> a0800a9678b22776bd29dba589472b05e92fae9d
    }

}

