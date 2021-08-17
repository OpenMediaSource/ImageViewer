TEMPLATE = lib
CONFIG += dll
CONFIG += c++11
CONFIG += object_parallel_to_source

TARGET = libImageView
DESTDIR = lib

UTILS_INCLUDE=$$top_srcdir/ImageViewUtils/src
UTILS_LIB=$$top_srcdir/ImageViewUtils/lib

message($$top_srcdir)

message($$PWD)

message($$DESTDIR)

message($$TARGET)

SOURCES += $$files(src/*.cpp, true)

HEADERS += $$files(src/*.h, true) \
    src/grayprocess.h \
    src/imagestruct.h \
    src/rgbprocess.h \
    src/yuvprocess.h

INCLUDEPATH += $$UTILS_INCLUDE
LIBS += -L$$UTILS_LIB -lImageUtils
