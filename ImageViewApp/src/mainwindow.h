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
    void sizeChanged(QAction *action);
    void formatChanged(QAction *action);
    void fileChanged(QAction *action);
    void modeChanged(QAction *action);
    void getImageInfo();
    void showImage();
    //ui fresh slots
    void freshMenuSize();
    void freshMenuFormat();
};
#endif // MAINWINDOW_H
