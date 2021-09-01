TEMPLATE = lib
#CONFIG += dll
CONFIG += c++11
CONFIG += staticlib
CONFIG += object_parallel_to_source

TARGET = ImageView
DESTDIR = lib

UTILS_INCLUDE=$$top_srcdir/ImageViewUtils/src
UTILS_LIB=$$top_srcdir/ImageViewUtils/lib

SOURCES += $$files(src/*.cpp, true) \

HEADERS += $$files(src/*.h, true) \

INCLUDEPATH += $$UTILS_INCLUDE
LIBS += -L$$UTILS_LIB -lImageUtils
