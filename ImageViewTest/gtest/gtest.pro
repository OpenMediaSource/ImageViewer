TEMPLATE = lib
#CONFIG += dll
CONFIG += c++11
CONFIG += staticlib
CONFIG += object_parallel_to_source

TARGET = gtest

DESTDIR = lib

SOURCES += $$files(src/*.cc, true)

HEADERS += $$files(include/gtest/*.h, true)

INCLUDEPATH += include/

LIBS +=
