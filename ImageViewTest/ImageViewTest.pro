TEMPLATE = subdirs

SUBDIRS = UnitTest GTest

UnitTest.subdir = UnitTest

GTest.subdir = gtest

UnitTest.depends = gtest
