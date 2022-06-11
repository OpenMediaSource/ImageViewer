#include "mainwindow.h"
#include "ui_mainwindow.h"


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    connect(ui->menuFile,SIGNAL(triggered(QAction *)),this,SLOT(fileChanged(QAction *)));
    connect(ui->comboBoxSize,SIGNAL(currentIndexChanged(QString)),this,SLOT(sizeChanged(QString)));
    connect(ui->lineEditW,SIGNAL(editingFinished()),this,SLOT(textSizeChanged()));
    connect(ui->lineEditW,SIGNAL(returnPressed()),this,SLOT(textSizeChanged()));
    connect(ui->lineEditH,SIGNAL(editingFinished()),this,SLOT(textSizeChanged()));
    connect(ui->lineEditH,SIGNAL(returnPressed()),this,SLOT(textSizeChanged()));

    connect(ui->comboBoxCSpace,SIGNAL(currentIndexChanged(int)),this,SLOT(colorSpaceChanged(int)));
    connect(ui->comboBoxCFormat,SIGNAL(currentIndexChanged(QString)),this,SLOT(colorFormatChanged(QString)));
    connect(ui->canvasWidget,SIGNAL(updateCanvasNotice(QString)),this,SLOT(noticeQString(QString)));

    connect(this,SIGNAL(updateCanvasPath(QString)),ui->canvasWidget,SLOT(updateImagePath(QString)));
    connect(this,SIGNAL(clearCanvasPath(QString)),ui->canvasWidget,SLOT(clearImagePath(QString)));
    connect(this,SIGNAL(updateCanvasWidth(int)),ui->canvasWidget,SLOT(updateImageWidth(int)));
    connect(this,SIGNAL(updateCanvasHeight(int)),ui->canvasWidget,SLOT(updateImageHeight(int)));
    connect(this,SIGNAL(updateCanvasFormat(int)),ui->canvasWidget,SLOT(updateImageFormat(int)));
}

MainWindow::~MainWindow()
{
    disconnect(ui->menuFile,0,0,0);
    disconnect(ui->comboBoxSize,0,0,0);
    disconnect(ui->comboBoxCSpace,0,0,0);
    disconnect(ui->comboBoxCFormat,0,0,0);
    delete ui;
}
void MainWindow::noticeQString(QString text)
{
//    ui->textEditNotice->setText(text);
     ui->textEditNotice->append(text);
}

void MainWindow::sizeChanged(QString sizeString)
{
    qDebug("this is a sizeChanged test");
    QString width="0",height="0";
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
    ui->lineEditH->setText(height);
    ui->lineEditW->setText(width);
    emit updateCanvasWidth(width.toInt());
    emit updateCanvasHeight(height.toInt());
}
void MainWindow::textSizeChanged()
{
    qDebug("this is a sizeChanged test");
    QString height=ui->lineEditH->text();
    emit updateCanvasHeight(height.toInt());
    QString width=ui->lineEditW->text();
    emit updateCanvasWidth(width.toInt());
}
void MainWindow::colorSpaceChanged(int index)
{
    qDebug("this is a formatChanged test");
    int formatindex=0;
    switch (index) {
    case 0:formatindex=0;break;
    case 1:formatindex=3;break;
    case 2:formatindex=26;break;
    case 3:formatindex=40;break;
    default:break;
    }
    ui->comboBoxCFormat->setCurrentIndex(formatindex);
}
void MainWindow::colorFormatChanged(QString format)
{
    qDebug("this is a formatChanged test");
    int index=mapStringToFormat(format.toStdString());
    emit updateCanvasFormat(index);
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
        ui->listWidget->addItem(fileName);
        emit updateCanvasPath(fileName);
    }
    else if(action->text()==tr("Close"))
    {
        int index=ui->listWidget->currentRow();
        QListWidgetItem* item=ui->listWidget->item(index);
        ui->listWidget->removeItemWidget(item);
        emit clearCanvasPath(item->text());
    }
    else if(action->text()==tr("Exit"))
    {
        if (!(QMessageBox::information(this,tr("exit tip"),tr("Do you really want exit ?"),tr("Yes"),tr("No"))))
             {
                   qApp->exit(0);
             }
    }

}
