cmake_minimum_required(VERSION 3.0)

project(ImageViewTest)

set(TARGET ${PROJECT_NAME})
set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../ImageViewLib)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/gtest/src SRC_FILE)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/gtest/include)
include_directories(${ImageViewLibDir}/src)

link_directories(${ImageViewLibDir}/lib)

add_executable(${TARGET} ${SRC_FILE})

target_link_libraries(${TARGET} ImageView )