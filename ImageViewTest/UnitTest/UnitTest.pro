TEMPLATE = app

CONFIG += c++1z
CONFIG -= debug_and_release
CONFIG -= app_bundled

TARGET = ImageViewTest

INCLUDEPATH += $$top_srcdir/ImageViewLib/src
INCLUDEPATH += $$top_srcdir/ImageViewTest/gtest/include
INCLUDEPATH += $$top_srcdir/ImageViewTest/gtest

LIBS += -L$$top_builddir/ImageViewLib -lImageViewLib
LIBS += -L$$top_builddir/ImageViewTest -lgtest

SOURCES += $$files(src/*.cpp, true)
HEADERS += $$files(src/*.h, true)

