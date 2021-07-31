QT += core

TEMPLATE = lib
CONFIG += staticlib
CONFIG += c++11
CONFIG -= debug_and_release
CONFIG += object_parallel_to_source

SOURCES += $$files(src/*.cpp, true) \
    src/YUVProcess.cpp \
    src/imagehander.cpp \
    src/imageutils.cpp \
    src/log.cpp \
    src/rgb2yuv.cpp \
    src/yuv2rgb.cpp \
    src/yuv2rgb.cpp
HEADERS += $$files(src/*.h, true) \
    src/imagehander.h \
    src/imageprocess.h \
    src/imageutils.h \
    src/log.h \
    src/rgb2yuv.h \
    src/yuv2rgb.h

INCLUDEPATH += src/

