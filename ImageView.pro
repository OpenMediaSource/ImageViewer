TEMPLATE = subdirs
SUBDIRS =ImageViewUtils ImageViewLib ImageViewApp

message($$top_srcdir)
message($$top_builddir)

ImageViewApp.depends = ImageViewLib ImageViewUtils
