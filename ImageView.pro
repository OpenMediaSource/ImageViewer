TEMPLATE = subdirs
SUBDIRS =ImageViewUtils ImageViewLib ImageViewTest ImageViewApp

ImageViewLib.subdir = ImageViewLib
ImageViewUtils.subdir = ImageViewUtils
ImageViewTest.subdir = ImageViewTest
ImageViewApp.subdir = ImageViewApp


ImageViewApp.depends = ImageViewLib
ImageViewTest.depends = ImageViewLib
ImageViewUtils.depends = ImageViewLib
