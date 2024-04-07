TEMPLATE = subdirs
#SUBDIRS =ImageViewUtils ImageViewLib ImageViewTest ImageViewApp
SUBDIRS =ImageViewUtils ImageViewLib ImageViewApp

ImageViewLib.subdir = ImageViewLib
ImageViewUtils.subdir = ImageViewUtils
#ImageViewTest.subdir = ImageViewTest
ImageViewApp.subdir = ImageViewApp

ImageViewApp.depends = ImageViewLib
#ImageViewTest.depends = ImageViewLib
ImageViewUtils.depends = ImageViewLib
