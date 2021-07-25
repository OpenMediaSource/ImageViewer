QT += core

TEMPLATE = lib
CONFIG += staticlib
CONFIG += c++11
CONFIG -= debug_and_release
CONFIG += object_parallel_to_source

SOURCES += $$files(src/*.cpp, true) \
    src/imagehander.cpp
HEADERS += $$files(src/*.h, true) \
    src/imagehander.h

INCLUDEPATH += src/

