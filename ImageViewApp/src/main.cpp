#include "mainwindow.h"
#include <QApplication>
#include <QDebug>
#include "config.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWindow w;
    w.show();
    qDebug()<<"build time : "<<SYSTEM_TIME;
    return a.exec();
}
