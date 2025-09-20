TEMPLATE = lib
CONFIG += dll
CONFIG += c++11
CONFIG += staticlib
#CONFIG += object_parallel_to_source

QMAKE_CFLAGS = -fPIC -fpermissive -Wunused-value
QMAKE_CXXFLAGS = -fPIC -fpermissive -Wunused-value

TARGET = ImageView
DESTDIR = lib

SOURCES += $$files(src/*.cpp, true)

HEADERS += $$files(src/*.h, true)

INCLUDEPATH +=

LIBS +=
