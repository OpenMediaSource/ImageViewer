QT += core gui widgets

TARGET = ImageViewer
TEMPLATE = app
CONFIG += c++11
QMAKE_CFLAGS = -fPIC -fpermissive -Wunused-value
QMAKE_CXXFLAGS = -fPIC -fpermissive -Wunused-value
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
INCLUDEPATH += $$top_srcdir/ImageViewApp/src

LIBS += -L../ImageViewLib/lib -lImageView

SOURCES += $$files(src/*.cpp, true)
HEADERS += $$files(src/*.h, true)

FORMS += \
    res/mainwindow.ui \
    res/filetoolbox.ui \
    res/hexwidget.ui \
    res/imagetabwidget.ui \

DISTFILES += \
    res/app.ico \

CONFIG      += console
#CONFIG      += debug

RC_ICONS = res/app.ico

