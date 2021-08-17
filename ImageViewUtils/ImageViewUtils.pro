TEMPLATE = lib
CONFIG += staticlib
CONFIG += c++11
CONFIG += object_parallel_to_source

TARGET = ImageUtils
DESTDIR = lib

SOURCES += $$files(src/*.cpp, true) \

HEADERS += $$files(src/*.h, true) \

