#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMessageBox>
#include <QFileDialog>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPropertyAnimation>
#include "filetoolbox.h"
#include "imagetabwidget.h"
QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    Ui::MainWindow *ui;
    Ui::FileToolBox *fileToolBox_ui;
    Ui::ImageTabWidget *imageTabWidget_ui;
    QString curFilename;
    QString winTitleString;


public slots:
    void widthTextChanged();
    void heightTextChanged();
    void fileChanged(QAction * action);
    void colorFormatChanged(QString format);
    void noticeQString(QString text);
    // void viewSettingFrame(bool checked);
signals:
    void updateCanvasPath(QString path);
    void clearCanvasPath(QString path);
    void updateCanvasWidth(int width);
    void updateCanvasHeight(int height);
    void updateCanvasFormat(int format);
    void saveCanvasImage(QString file);
    void updateCanvasScale(float);
protected:
    bool eventFilter(QObject *obj, QEvent *event)override;
    void mouseDoubleClickEvent(QMouseEvent *event)override;
    // void resizeEvent(QResizeEvent *event)override;
private:
    // QPropertyAnimation *m_propertyAnimation;
    bool showSettingFrame;
    bool showDebugFrame;
    // FileToolBox *toolBox;
    // ImageTabWidget *imgTabWidget;
};
#endif // MAINWINDOW_H
