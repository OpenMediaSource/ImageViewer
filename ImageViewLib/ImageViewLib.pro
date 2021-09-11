TEMPLATE = lib
#CONFIG += dll
CONFIG += c++11
CONFIG += staticlib
CONFIG += object_parallel_to_source

TARGET = ImageView
DESTDIR = lib

SOURCES += $$files(src/*.cpp, true) \

HEADERS += $$files(src/*.h, true) \

INCLUDEPATH +=

LIBS +=
