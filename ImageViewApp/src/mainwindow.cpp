#include "mainwindow.h"
#include "ui_mainwindow.h"


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    connect(ui->menuFile,SIGNAL(triggered(QAction *)),this,SLOT(fileChanged(QAction *)));
    connect(ui->comboBoxSize,SIGNAL(currentIndexChanged(QString)),this,SLOT(sizeChanged(QString)));
    connect(ui->comboBoxCSpace,SIGNAL(currentIndexChanged(QString)),this,SLOT(colorSpaceChanged(QString)));
    connect(ui->comboBoxCFormat,SIGNAL(currentIndexChanged(QString)),this,SLOT(colorFormatChanged(QString)));
}

MainWindow::~MainWindow()
{
    disconnect(ui->menuFile,0,0,0);

    delete ui;
}

void MainWindow::sizeChanged(QString sizeString)
{
    qDebug("this is a sizeChanged test");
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
    ui->textEditH->setText(height);
    ui->textEditW->setText(width);
    ui->widget->update();
}
void MainWindow::colorSpaceChanged(QString str)
{
    qDebug("this is a formatChanged test");
}
void MainWindow::colorFormatChanged(QString str)
{
    qDebug("this is a formatChanged test");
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
        }
        ui->listWidget->addItem(fileName);
    }
    else if(action->text()==tr("Close"))
    {
        int index=ui->listWidget->currentRow();
        QListWidgetItem* item=ui->listWidget->item(index);
        ui->listWidget->removeItemWidget(item);
    }
    else if(action->text()==tr("Exit"))
    {
        if (!(QMessageBox::information(this,tr("exit tip"),tr("Do you really want exit ?"),tr("Yes"),tr("No"))))
             {
                   qApp->exit(0);
             }
    }

}
