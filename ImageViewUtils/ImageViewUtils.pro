TEMPLATE = app
CONFIG += c++11
CONFIG += console
TARGET = ImageViewer
DESTDIR = bin

SOURCES += $$files(src/*.cpp, true) \

HEADERS += $$files(src/*.h, true) \

INCLUDEPATH += ../ImageViewLib/src

LIBS += -L../ImageViewLib/lib -lImageView
