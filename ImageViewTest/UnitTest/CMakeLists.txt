cmake_minimum_required(VERSION 3.16)
project(ImageViewTest)

set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../../ImageViewLib)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)


include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../gtest/include)
include_directories(${ImageViewLibDir}/image)
include_directories(${ImageViewLibDir}/utils)
include_directories(${ImageViewLibDir}/process)
include_directories(${ImageViewLibDir}/io)
include_directories(${ImageViewLibDir}/io/stb)
include_directories(${ImageViewLibDir}/common)
include_directories(${ImageViewLibDir})
link_directories(${ImageViewLibDir})

add_executable(ImageViewTest ${SRC_FILE})
target_link_libraries(ImageViewTest gtest ImageView)

add_test(NAME ImageViewTest COMMAND ImageViewTest)

