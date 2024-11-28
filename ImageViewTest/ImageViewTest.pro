TEMPLATE = subdirs
QMAKE_CFLAGS = -fPIC -fpermissive
QMAKE_CXXFLAGS = -fPIC -fpermissive
SUBDIRS = UnitTest GTest

UnitTest.subdir = UnitTest

GTest.subdir = gtest

