#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMessageBox>
#include <QFileDialog>
#include <QMouseEvent>
#include <QWheelEvent>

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
    QString curFilename;
    QString winTitleString;
    void loadSupportedFormat();


public slots:
    void widthTextChanged();
    void heightTextChanged();
    void fileChanged(QAction * action);
    void colorFormatChanged(QString format);
    void noticeQString(QString text);
    void hideInputArea();
    void showInputArea();
    void hideOpsArea();
    void showOpsArea();
    void freshCanvasWidth(int width);
    void freshCanvasHeight(int height);
    void freshCanvasFormat(int format);
signals:
    void updateCanvasPath(QString path);
    void clearCanvasPath(QString path);
    void updateCanvasWidth(int width);
    void updateCanvasHeight(int height);
    void updateCanvasFormat(int format);
    void saveCanvasImage(QString file);
    void updateCanvasScale(float);
protected:
#if 0
    //void enterEvent(QEvent *event)override; //QT older version(such as 5.15)  enter event
    // void enterEvent(QEnterEvent *event)override;//QT newer version(such as 6.0.0)  enter event
    void enterEvent(QEvent *event)override;
    void leaveEvent(QEvent *event)override;
    void mousePressEvent(QMouseEvent *event)override;
    void mouseReleaseEvent(QMouseEvent *event)override;
    void wheelEvent(QWheelEvent *event) override;
#endif
    void mouseDoubleClickEvent(QMouseEvent *event)override;
    void mouseMoveEvent(QMouseEvent *event)override;
};
#endif // MAINWINDOW_H
