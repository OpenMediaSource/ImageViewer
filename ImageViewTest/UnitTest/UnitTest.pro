TEMPLATE = app

CONFIG += c++1z
CONFIG -= debug_and_release
CONFIG -= app_bundled

TARGET = ImageViewTest

INCLUDEPATH += $$top_srcdir/ImageViewLib/src
INCLUDEPATH += $$top_srcdir/ImageViewTest/gtest/include
INCLUDEPATH += $$top_srcdir/ImageViewTest/gtest

LIBS += -L$$top_builddir/ImageViewLib -lImageViewLib

SOURCES += $$files(src/*.cpp, true)
HEADERS += $$files(src/*.h, true)

SOURCES += $$files(gtest/src/*.cc, true)
HEADERS += $$files(gtest/include/gtest/*.h, true)
