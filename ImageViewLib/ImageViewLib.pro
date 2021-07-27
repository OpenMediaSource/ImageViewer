QT += core

TEMPLATE = lib
CONFIG += staticlib
CONFIG += c++11
CONFIG -= debug_and_release
CONFIG += object_parallel_to_source

SOURCES += $$files(src/*.cpp, true) \
    src/YUVProcess.cpp \
    src/imagehander.cpp \
    src/log.cpp
HEADERS += $$files(src/*.h, true) \
    src/imagehander.h \
    src/imageprocess.h \
    src/log.h

INCLUDEPATH += src/

