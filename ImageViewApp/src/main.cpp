#include "mainwindow.h"
#include <QApplication>
#include <QDebug>
#if DEBUG
#include "config.h"
#endif
int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWindow w;
    w.show();
#if DEBUG
    qDebug()<<"build time : "<<SYSTEM_TIME;
#endif
    return a.exec();
}
