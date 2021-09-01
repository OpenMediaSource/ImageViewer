TEMPLATE = subdirs
SUBDIRS =ImageViewUtils ImageViewLib ImageViewApp

ImageViewApp.subdir = ImageViewApp
ImageViewLib.subdir = ImageViewLib

ImageViewApp.depends = ImageViewLib ImageViewUtils

UNITTESTS {
  SUBDIRS += ImageViewTest
  ImageViewTest.subdir = ImageViewTest
  ImageViewTest.depends = ImageViewLib
}
