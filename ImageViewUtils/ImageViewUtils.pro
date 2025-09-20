TEMPLATE = app
CONFIG += c++11
CONFIG += console
TARGET = ImageViewer
DESTDIR = bin
QMAKE_CFLAGS = -fPIC -fpermissive
QMAKE_CXXFLAGS = -fPIC -fpermissive

SOURCES += $$files(src/*.cpp, true) \
    src/xgetopt.c

HEADERS += $$files(src/*.h, true) \

INCLUDEPATH += ../ImageViewLib/src

LIBS += -L../ImageViewLib/lib -lImageView
