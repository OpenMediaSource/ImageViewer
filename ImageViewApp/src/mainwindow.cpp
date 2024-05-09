#include <QDebug>
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "imageutils.h"


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    connect(ui->menuFile,SIGNAL(triggered(QAction *)),this,SLOT(fileChanged(QAction *)));

    connect(ui->lineEditW,SIGNAL(editingFinished()),this,SLOT(widthTextChanged()));
    connect(ui->lineEditW,SIGNAL(returnPressed()),this,SLOT(widthTextChanged()));
    connect(ui->lineEditH,SIGNAL(editingFinished()),this,SLOT(heightTextChanged()));
    connect(ui->lineEditH,SIGNAL(returnPressed()),this,SLOT(heightTextChanged()));

    connect(ui->comboBoxCFormat,SIGNAL(currentTextChanged(QString)),this,SLOT(colorFormatChanged(QString)));
    connect(ui->canvasWidget,SIGNAL(updateCanvasNotice(QString)),this,SLOT(noticeQString(QString)));
    connect(ui->toolButton,SIGNAL(clicked(bool)),this,SLOT(viewSettingFrame(bool)));

    connect(this,SIGNAL(saveCanvasImage(QString)),ui->canvasWidget,SLOT(saveImagePath(QString)));
    connect(this,SIGNAL(updateCanvasPath(QString)),ui->canvasWidget,SLOT(updateImagePath(QString)));
    connect(this,SIGNAL(clearCanvasPath(QString)),ui->canvasWidget,SLOT(clearImagePath(QString)));
    connect(this,SIGNAL(updateCanvasWidth(int)),ui->canvasWidget,SLOT(updateImageWidth(int)));
    connect(this,SIGNAL(updateCanvasHeight(int)),ui->canvasWidget,SLOT(updateImageHeight(int)));
    connect(this,SIGNAL(updateCanvasFormat(int)),ui->canvasWidget,SLOT(updateImageFormat(int)));
    connect(this,SIGNAL(updateCanvasScale(float)),ui->canvasWidget,SLOT(updateImageScale(float)));
    connect(ui->canvasWidget,SIGNAL(freshImageWidth(int)),this,SLOT(freshCanvasWidth(int)));
    connect(ui->canvasWidget,SIGNAL(freshImageHeight(int)),this,SLOT(freshCanvasHeight(int)));
    connect(ui->canvasWidget,SIGNAL(freshImageFormat(int)),this,SLOT(freshCanvasFormat(int)));
    winTitleString=windowTitle();
    curFilename="";
    showSettingFrame=false;
    loadSupportedFormat();
    ui->textBrowser->installEventFilter(this);
    // ui->frameNotice->installEventFilter(this);
    // ui->frameSetting->installEventFilter(this);
}

MainWindow::~MainWindow()
{
    disconnect(ui->menuFile,0,0,0);
    disconnect(ui->comboBoxCFormat,0,0,0);
    disconnect(ui->canvasWidget,0,0,0);
    disconnect(ui->menuFile,0,0,0);
    disconnect(ui->lineEditW,0,0,0);
    disconnect(ui->lineEditH,0,0,0);
    delete ui;
}
void MainWindow::noticeQString(QString text)
{
     ui->textBrowser->append(text);
}
void MainWindow::widthTextChanged()
{
    qDebug()<<"width txt changed ";
    QString width=ui->lineEditW->text();
    emit updateCanvasWidth(width.toInt());
}
void MainWindow::heightTextChanged()
{
    qDebug()<<"height txt changed ";
    QString height=ui->lineEditH->text();
    emit updateCanvasHeight(height.toInt());
}
void MainWindow::colorFormatChanged(QString format)
{
    qDebug()<<"format txt changed ";
    int imageFormat=mapStringToFormat(format.toStdString());
    emit updateCanvasFormat(imageFormat);
}
void MainWindow::loadSupportedFormat()
{
    ui->comboBoxCFormat->clear();
    QStringList options;
    options.clear();
    std::vector<ImgFormat> supportFormats=querySupportFormats();
    for(int i=0;i<supportFormats.size();i++)
    {
        options.append(QString::fromStdString(mapFormatToString(supportFormats[i])));
    }
    ui->comboBoxCFormat->addItems(options);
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
void MainWindow::viewSettingFrame(bool checked)
{
    QString notice=QString("view setting frame is %1").arg(showSettingFrame);
    noticeQString(notice);
    ui->toolButton->setArrowType(showSettingFrame?Qt::RightArrow:Qt::LeftArrow);
    ui->frameSetting->setVisible(showSettingFrame);
    showSettingFrame=showSettingFrame?false:true;
}

void MainWindow::freshCanvasWidth(int width)
{
    QString notice=QString("%1").arg(width);
    ui->lineEditW->setText(notice);
}
void MainWindow::freshCanvasHeight(int height)
{
    QString notice=QString("%1").arg(height);
    ui->lineEditH->setText(notice);
}
void MainWindow::freshCanvasFormat(int format)
{
    int idx=ui->comboBoxCFormat->findText(QString::fromStdString(mapFormatToString(format)));
    ui->comboBoxCFormat->setCurrentIndex(idx);
}
bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == ui->textBrowser)
     {
        if (event->type() == QEvent::MouseMove)
         {
            QMouseEvent* ev = static_cast<QMouseEvent*>(event);
            if(ev->button()==Qt::LeftButton)
            {
                QString notice=QString("textBrowser event caped");
                noticeQString(notice);
            }
            // return ui->canvasWidget->event(event);
            return QWidget::eventFilter(obj, event);
         }
         else
         {
            return true;
         }

     }
     else
     {
        return true;
     }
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