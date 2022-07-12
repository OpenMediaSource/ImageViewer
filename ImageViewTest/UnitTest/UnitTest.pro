TEMPLATE = app

#CONFIG += c++1z
#CONFIG -= app_bundled
#TARGET = ImageViewer
CONFIG += c++11
TARGET = ImageViewTest

INCLUDEPATH += $$top_srcdir/ImageViewLib/src
INCLUDEPATH += $$top_srcdir/ImageViewTest/gtest/include
INCLUDEPATH += $$top_srcdir/ImageViewTest/gtest

LIBS += -L$$top_builddir/ImageViewLib/lib -lImageView
LIBS += -L$$top_builddir/ImageViewTest/gtest/lib -lgtest


DEFINES += SRC_DIR=$$top_srcdir/ImageViewTest/testImage/
DEFINES += DST_DIR=$$top_srcdir/ImageViewTest/outImage/

SOURCES += $$files(src/*.cpp, true)
HEADERS += $$files(src/*.h, true)

