
project(ImageIO)

cmake_minimum_required(VERSION 3.10)

#set(CMAKE_BUILD_TYPE Debug)
#set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 17)          
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF) 

file(GLOB SRC_FILE 
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/imagetiff)

add_library(ImageIO OBJECT ${SRC_FILE} $<TARGET_OBJECTS:ImageTiff>)
#add_library(ImageIO STATIC ${SRC_FILE})
# add_library(ImageIO SHARED ${SRC_FILE})
