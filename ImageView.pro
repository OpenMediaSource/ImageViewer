TEMPLATE = subdirs
SUBDIRS = ImageViewLib ImageViewApp

ImageViewApp.depends = ImageViewLib

UNITTESTS {
  SUBDIRS += ImageViewTest
  YUViewUnitTest.depends =  ImageViewLib
}
