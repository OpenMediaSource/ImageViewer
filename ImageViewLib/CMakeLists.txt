
project(ImageViewLib)

cmake_minimum_required(VERSION 3.10)

set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_SKIP_RPATH FALSE)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -fpermissive" )
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fPIC -fpermissive")

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

#add_library(ImageView STATIC ${SRC_FILE})

add_library(ImageView SHARED ${SRC_FILE})
