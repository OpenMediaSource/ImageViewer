TEMPLATE = lib
CONFIG += app
CONFIG += c++11
CONFIG += object_parallel_to_source

TARGET = ImageUtils
DESTDIR = bin

SOURCES += $$files(src/*.cpp, true)

HEADERS += $$files(src/*.h, true)

INCLUDEPATH += $$top_srcdir/ImageViewLib/src
LIBS += -L$$top_builddir/ImageViewLib -lImageViewLib
