
project(ImageViewLib)

cmake_minimum_required(VERSION 3.10)
set(CMAKE_C_COMPILER "gcc")
set(CMAKE_CXX_COMPILER "g++")

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

#add_library(ImageView STATIC ${SRC_FILE})

add_library(ImageView SHARED ${SRC_FILE})
