TEMPLATE = app
CONFIG += c++11
CONFIG += console
TARGET = ImageViewer
DESTDIR = bin

SOURCES += $$files(src/*.cpp, true) \

HEADERS += $$files(src/*.h, true) \

INCLUDEPATH += $$top_srcdir/ImageViewLib/src

LIBS += -L$$top_builddir/ImageViewLib/lib -lImageView
