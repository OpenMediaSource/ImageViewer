#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMessageBox>
#include <QFileDialog>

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

public slots:
    void sizeChanged(QString sizeString);
    void textSizeChanged();
    void fileChanged(QAction * action);
    void colorFormatChanged(QString format);
    void colorSpaceChanged(int index);
    void noticeQString(QString text);


signals:
    void updateCanvasPath(QString path);
    void clearCanvasPath(QString path);
    void updateCanvasWidth(int width);
    void updateCanvasHeight(int height);
    void updateCanvasFormat(int format);
};
#endif // MAINWINDOW_H
