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
    connect(ui->canvasWidget,SIGNAL(hideInputWindow()),this,SLOT(hideInputArea()));
    connect(ui->canvasWidget,SIGNAL(showInputWindow()),this,SLOT(showInputArea()));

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
    // connect(ui->textEditNotice,SIGNAL(textChanged()),this,[=](){ui->textEditNotice->moveCursor(QTextCursor::End)});
    // hideInputArea();
    // QString notice=QString("Qframe rest to (%1,%2,%3,%4)").arg(x).arg(y);
    // noticeQString(notice);
    winTitleString=windowTitle();
    curFilename="";
    loadSupportedFormat();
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
//    ui->textEditNotice->setText(text);
    qDebug()<<"notice:"<<text;
    //  ui->textEditNotice->append(text);
     ui->textEditNotice->append(text);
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
void MainWindow::hideInputArea()
{
    // qDebug()<<"hide area";
    if(ui->frame->isVisible())
       ui->frame->setVisible(false);
}
void MainWindow::showInputArea()
{
    // qDebug()<<"show area";
    if(ui->frame->isVisible()==false)
        ui->frame->setVisible(true);
}
void MainWindow::hideOpsArea()
{
    // qDebug()<<"hide area";
    if(ui->frameOps->isVisible())
       ui->frameOps->setVisible(false);
}
void MainWindow::showOpsArea()
{
    // qDebug()<<"show area";s
    if(ui->frameOps->isVisible()==false)
        ui->frameOps->setVisible(true);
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
#if 0
for(int m = 0; m < ui->comboBoxCFormat->count(); m++)
{
    if(ui->comboBoxCFormat->itemText(m) == QString::fromStdString(mapFormatToString(format)))
    {

    }
}
#endif
}
#if 0
// void MainWindow::enterEvent(QEnterEvent *event)
void MainWindow::enterEvent(QEvent *event)
{
    // QString notice=QString("enter widget area");
    // noticeQString(notice);
}
void MainWindow::leaveEvent(QEvent *event)
{
    // QString notice=QString("leave widget area");
    // noticeQString(notice);
}
void MainWindow::mousePressEvent(QMouseEvent *event)
{
    // QString notice=QString("press mouse");
    // noticeQString(notice);
}
void MainWindow::mouseReleaseEvent(QMouseEvent *event)
{
    // QString notice=QString("release mouse");
    // noticeQString(notice);
}

void MainWindow::wheelEvent(QWheelEvent *event)
{
    const double delta = event->angleDelta().y() / 8;
    static double scaleFactor=1.0;
    scaleFactor += (delta * 0.001);
    scaleFactor = qBound(0.1, scaleFactor, 10.0); // 限制缩放级别
    QString notice=QString("current image scale factor is %1").arg(scaleFactor);
    noticeQString(notice);
    if(scaleFactor!=1.0)
    {
        emit updateCanvasScale(scaleFactor);
    }
}
#endif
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
void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
    QPointF mfpos=event->localPos();
    // QString notice=QString("relative move mouse to (%1,%2)").arg(mfpos.x()).arg(mfpos.y());
    // noticeQString(notice);
    QRect rrect=ui->frame->frameGeometry();
    // notice=QString("inputframe area pos (%1,%2,%3,%4)").arg(rrect.topLeft().x()).arg(rrect.topLeft().y()).arg(rrect.bottomRight().x()).arg(rrect.bottomRight().y());
    // noticeQString(notice);
    QPoint ltpos=ui->frame->mapToGlobal(rrect.topLeft());
    QPoint btpos=ui->frame->mapToGlobal(rrect.bottomRight());
    QPoint mpos=ui->frame->mapToGlobal(mfpos.toPoint());
    QRect frect=QRect(ltpos,btpos);
    // QPoint rbpos=ui->frame->mapTo(ui->frame,rrect.bottomRight());
    // QPoint rpos=ui->frame->mapFromGlobal(QPoint(apos.x(),apos.y()));
    // notice=QString("global move mouse to (%1,%2),frame area pos (%3,%4,%5,%6)").arg(mpos.x()).arg(mpos.y()).arg(ltpos.x()).arg(ltpos.y()).arg(btpos.x()).arg(btpos.y());
    // noticeQString(notice);
    // // QRect rect=ui->frame->frameRect();
    // QRect rect=ui->frame->frameGeometry();
    // // QRect rect=ui->frame->mapToGlobal(ui->frame->frameRect());
    // notice=QString("move mouse to qframe (%1,%2,%3,%4)").arg(ltpos.x()).arg(ltpos.y()).arg(rbpos.x()).arg(rbpos.y());
    // noticeQString(notice);
    if(frect.contains(mpos))
    {
        showInputArea();
        // notice=QString("move mouse to qframe (%1,%2,%3,%4)").arg(ltpos.x()).arg(ltpos.y()).arg(btpos.x()).arg(btpos.y());
        // noticeQString(notice);
    }
    else
    {
        hideInputArea();
    }
    rrect=ui->frameOps->frameGeometry();
    ltpos=ui->frameOps->mapToGlobal(rrect.topLeft());
    btpos=ui->frameOps->mapToGlobal(rrect.bottomRight());
    mpos=ui->frameOps->mapToGlobal(mfpos.toPoint());
    frect=QRect(ltpos,btpos);
    // notice=QString("opsframe area pos (%1,%2,%3,%4)").arg(rrect.topLeft().x()).arg(rrect.topLeft().y()).arg(rrect.bottomRight().x()).arg(rrect.bottomRight().y());
    // noticeQString(notice);
    if(frect.contains(mpos))
    {
        showOpsArea();
        // notice=QString("move mouse to qopsframe (%1,%2,%3,%4)").arg(ltpos.x()).arg(ltpos.y()).arg(btpos.x()).arg(btpos.y());
        // noticeQString(notice);
    }
    else
    {
        hideOpsArea();
    }
}