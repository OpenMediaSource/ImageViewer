
project(ImageTiff)

cmake_minimum_required(VERSION 3.10)

#set(CMAKE_BUILD_TYPE Debug)
#set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 17)          
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF) 

file(GLOB SRC_FILE 
    ${CMAKE_CURRENT_SOURCE_DIR}/*.c)

add_library(ImageTiff OBJECT ${SRC_FILE})
#add_library(ImageTiff STATIC ${SRC_FILE})
# add_library(ImageTiff SHARED ${SRC_FILE})
