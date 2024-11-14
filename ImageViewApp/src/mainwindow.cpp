#include <QDebug>
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "imageutils.h"
#include <QDockWidget>


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    toolBox=new FileToolBox(this);
    imgTabWidget = new ImageTabWidget(this);
    QString str = QString("Dock %1").arg(0);
    QDockWidget *dock = new QDockWidget(str, this);
    dock->setMinimumWidth(60);
    dock->setAllowedAreas(Qt::AllDockWidgetAreas);
    dock->setWindowTitle ("Central");
    dock->setFeatures (QDockWidget::NoDockWidgetFeatures);
    dock->setWidget (toolBox);
    addDockWidget(Qt::DockWidgetArea::LeftDockWidgetArea, dock);
    // ui->gridLayout->addWidget(toolBox,0,0,1,1);
    ui->gridLayout->addWidget(imgTabWidget,0,1,1,10);
    connect(ui->menuFile,SIGNAL(triggered(QAction *)),this,SLOT(fileChanged(QAction *)));

    connect(toolBox->lineEditW, SIGNAL(editingFinished()), this, SLOT(widthTextChanged()));
    connect(toolBox->lineEditW, SIGNAL(returnPressed()), this, SLOT(widthTextChanged()));
    connect(toolBox->lineEditH, SIGNAL(editingFinished()), this, SLOT(heightTextChanged()));
    connect(toolBox->lineEditH, SIGNAL(returnPressed()), this, SLOT(heightTextChanged()));
    connect(toolBox->comboBoxCFormat,SIGNAL(currentTextChanged(QString)),this,SLOT(colorFormatChanged(QString)));
    connect(imgTabWidget->imgCanvas,SIGNAL(updateCanvasNotice(QString)),this,SLOT(noticeQString(QString)));

    connect(this,SIGNAL(saveCanvasImage(QString)),imgTabWidget->imgCanvas,SLOT(saveImagePath(QString)));
    connect(this,SIGNAL(updateCanvasPath(QString)),imgTabWidget->imgCanvas,SLOT(updateImagePath(QString)));
    connect(this,SIGNAL(clearCanvasPath(QString)),imgTabWidget->imgCanvas,SLOT(clearImagePath(QString)));
    connect(this,SIGNAL(updateCanvasWidth(int)),imgTabWidget->imgCanvas,SLOT(updateImageWidth(int)));
    connect(this,SIGNAL(updateCanvasHeight(int)),imgTabWidget->imgCanvas,SLOT(updateImageHeight(int)));
    connect(this,SIGNAL(updateCanvasFormat(int)),imgTabWidget->imgCanvas,SLOT(updateImageFormat(int)));
    connect(this,SIGNAL(updateCanvasScale(float)),imgTabWidget->imgCanvas,SLOT(updateImageScale(float)));
    connect(imgTabWidget->imgCanvas,SIGNAL(freshImageWidth(int)),toolBox,SLOT(freshCanvasWidth(int)));
    connect(imgTabWidget->imgCanvas,SIGNAL(freshImageHeight(int)),toolBox,SLOT(freshCanvasHeight(int)));
    connect(imgTabWidget->imgCanvas,SIGNAL(freshImageFormat(int)),toolBox,SLOT(freshCanvasFormat(int)));
    winTitleString=windowTitle();
    curFilename="";
    showSettingFrame=false;

    // ui->frameNotice->installEventFilter(this);
    // ui->frameSetting->installEventFilter(this);
}

MainWindow::~MainWindow()
{
    disconnect(ui->menuFile,0,0,0);
    disconnect(toolBox->lineEditW,0,0,0);
    disconnect(toolBox->lineEditH,0,0,0);
    disconnect(toolBox->comboBoxCFormat,0,0,0);
    disconnect(imgTabWidget->imgCanvas,0,0,0);
    delete ui;
}
void MainWindow::noticeQString(QString text)
{
    qDebug()<<text;
}
void MainWindow::widthTextChanged()
{
    qDebug()<<"width txt changed ";
    QString width=toolBox->lineEditW->text();
    emit updateCanvasWidth(width.toInt());
}
void MainWindow::heightTextChanged()
{
    qDebug()<<"height txt changed ";
    QString height=toolBox->lineEditH->text();
    emit updateCanvasHeight(height.toInt());
}
void MainWindow::colorFormatChanged(QString format)
{
    qDebug()<<"format txt changed ";
    int imageFormat=mapStringToFormat(format.toStdString());
    emit updateCanvasFormat(imageFormat);
}

void MainWindow::fileChanged(QAction * action)
{
    if(action->text()==tr("Open"))
    {
        //打开图片操作
        QString fileName = QFileDialog::getOpenFileName(
                    this, tr("open image file"),
                    "./", tr("All files (*.*);;Image files(*.bmp *.jpg *.pbm *.pgm *.png *.ppm *.xbm *.xpm);;YUV files (*.YUV *.yuv *.YUVA *.yuva);;RGB files (*.rgb *.RGB *.RGBA *.rgba);;RAW files (*.raw8 *.raw10 *.raw12 *.raw16)"));

        if(fileName.isEmpty())
        {
            QMessageBox mesg;
            mesg.warning(this,tr("warning"),tr("open image file failed !"));
            return;
        }
        curFilename=fileName;
        emit updateCanvasPath(fileName);
        setWindowTitle(winTitleString+QString("(%1)").arg(curFilename));
    }
    else if(action->text()==tr("Close"))
    {
        curFilename="";
        emit clearCanvasPath(curFilename);
    }
    else if(action->text()==tr("Exit"))
    {
        if (!(QMessageBox::information(this,tr("exit tip"),tr("Do you really want exit ?"),tr("Yes"),tr("No"))))
             {
                   qApp->exit(0);
             }
    }
    else if(action->text()==tr("Save"))
    {
        QString filter="";
        std::vector<ImgFormat> supportFormats=querySupportFormats();
        for(int i=0;i<supportFormats.size();i++)
        {
            QString format=QString::fromStdString(mapFormatToString(supportFormats[i]));
            QString str=QString("%1 files(*.%2);; ").arg(format).arg(format.toLower());
            filter+=str;
        }
        QString filePath = QFileDialog::getSaveFileName(nullptr, tr("Save Image"), tr("test.jpg"),filter);
        if (!filePath.isEmpty()) {
            QString notice=QString("save image %1").arg(filePath);
            noticeQString(notice);
            emit saveCanvasImage(filePath);
        }
        else
        {
            QMessageBox mesg;
            mesg.warning(this,tr("warning"),tr("save image file failed !"));
            return;
        }
    }

}
bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    // if (obj == ui->textBrowser)
    //  {
    //     if (event->type() == QEvent::MouseMove)
    //      {
    //         QMouseEvent* ev = static_cast<QMouseEvent*>(event);
    //         if(ev->button()==Qt::LeftButton)
    //         {
    //             QString notice=QString("textBrowser event caped");
    //             noticeQString(notice);
    //         }
    //      }
    //      else
    //      {
    //         return true;
    //      }

    //  }
    //  else
    //  {
    //     return true;
    //  }
    return MainWindow::eventFilter(obj, event);
}
void MainWindow::mouseDoubleClickEvent(QMouseEvent *event)
{
    // QString notice=QString("double click mouse");
    // noticeQString(notice);
    if(windowState()==Qt::WindowMaximized)
    {
        setWindowState(Qt::WindowNoState);
    }
    else if(windowState()==Qt::WindowNoState)
    {
        setWindowState(Qt::WindowMaximized);
    }
}