#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMessageBox>
#include <QFileDialog>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPropertyAnimation>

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
    void freshCanvasWidth(int width);
    void freshCanvasHeight(int height);
    void freshCanvasFormat(int format);
    void viewSettingFrame(bool checked);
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
};
#endif // MAINWINDOW_H
