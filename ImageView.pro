TEMPLATE = subdirs
SUBDIRS = ImageViewLib ImageViewApp ImageViewUtils

ImageViewApp.depends = ImageViewLib ImageViewUtils

UNITTESTS {
  SUBDIRS += ImageViewTest
  ImageViewTest.depends =  ImageViewLib ImageViewUtils
}
