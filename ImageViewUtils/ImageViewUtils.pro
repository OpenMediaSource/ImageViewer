TEMPLATE = lib
CONFIG += staticlib
CONFIG += c++11
CONFIG -= debug_and_release
CONFIG += object_parallel_to_source

TARGET = libImageUtils

SOURCES += $$files(src/*.cpp, true) \
    src/imageutils.cpp \
    src/log.cpp


HEADERS += $$files(src/*.h, true) \
    src/imageutils.h
    src/log.h

INCLUDEPATH += src/

