#ifndef __FILE_TOOLBOX_H
#define __FILE_TOOLBOX_H
#include <QToolBox>
#include <QComboBox>
#include <QWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QDockWidget>
#include <QMessageBox>

class FileToolBox : public QToolBox
{
    Q_OBJECT
public:
    QLineEdit *fileSizeEditLine;
    QLineEdit *lineEditW;
    QLineEdit *lineEditH;
    QComboBox *comboBoxCFormat;
    FileToolBox(QWidget *parent);
private slots:
    void freshCanvasWidth(int width);
    void freshCanvasHeight(int height);
    void freshCanvasFormat(int format);
    void freshImageWidth(int width);
    void freshImageHeight(int height);
    void freshImageFormat(int format);
    void freshFileSize(int bytes);

private:
    void setupUi();
    void loadSupportedFormat();
};
#endif