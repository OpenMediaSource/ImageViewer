cmake_minimum_required(VERSION 3.4.1)

project(ImageViewer)

set(ImageViewLibDir ${PROJECT_SOURCE_DIR}/ImageViewLib)
set(ImageViewUtilsDir ${PROJECT_SOURCE_DIR}/ImageViewUtils)
set(ImageViewTestDir ${PROJECT_SOURCE_DIR}/ImageViewTest)
set(ImageViewAppDir ${PROJECT_SOURCE_DIR}/ImageViewApp)

add_subdirectory(${ImageViewLibDir})
add_subdirectory(${ImageViewUtilsDir})
# add_subdirectory(${ImageViewTestDir})
add_subdirectory(${ImageViewAppDir})
