QT       += core gui
RC_ICONS = res/app.ico

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++11

TARGET = ImageViewer
# The following define makes your compiler emit warnings if you use
# any Qt feature that has been marked deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0


INCLUDEPATH += $$top_srcdir/ImageViewLib/src
LIBS += -L$$top_builddir/ImageViewLib -lImageViewLib

INCLUDEPATH += \
    src/ \

SOURCES += \
    src/imagedata.cpp \
    src/imagewidget.cpp \
    src/main.cpp \
    src/mainwindow.cpp

HEADERS += \
    src/imagedata.h \
    src/imagewidget.h \
    src/mainwindow.h

FORMS += \
    res/mainwindow.ui

DISTFILES += \
    res/app.ico \
