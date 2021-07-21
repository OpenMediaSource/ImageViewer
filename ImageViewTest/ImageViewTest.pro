TEMPLATE = app

CONFIG += c++1z
CONFIG -= debug_and_release
CONFIG -= app_bundled

TARGET = ImageViewTest

QT -= gui

INCLUDEPATH += $$top_srcdir/ImageViewLib/src
LIBS += -L$$top_builddir/ImageViewLib -lImageViewLib

SOURCES += $$files(src/*.cpp, true)
SOURCES += $$files(gtest/src/*.cc, true)
HEADERS += $$files(src/*.h, true)
HEADERS += $$files(gtest/include/*.h, true)
