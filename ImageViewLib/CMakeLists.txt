
project(ImageViewLib)

cmake_minimum_required(VERSION 3.10)
include(${PROJECT_SOURCE_DIR}/../config.cmake)

#set(CMAKE_BUILD_TYPE Debug)
#set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 17)          
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF) 


if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(STATUS "GCC compiler")
    add_compile_options(-Wall -Wextra -fPIC -fpermissive)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    message(STATUS "MSVC compiler")
    add_compile_options(/W3 /WX)
    add_compile_options(/MD)
    #disable some msvc warinig
    add_compile_options(/wd4018 /wd4244 /wd4806 /wd4996)
    #disable unsafe function warning
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
    message(STATUS "Other compiler")
endif()

file(GLOB SRC_FILE 
    ${CMAKE_CURRENT_SOURCE_DIR}/image/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/process/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/transfer/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/utils/*.cpp)

# find_library(HAS_PNG_LIB NAMES png)
# find_library(HAS_ZLIB_LIB NAMES zlib)
# find_library(HAS_JPEG_LIB NAMES jpeg)

if(HAS_PNG_LIB)
    add_definitions(-DHAS_PNG_LIB)
endif()
if(HAS_JPEG_LIB)
    add_definitions(-DHAS_JPEG_LIB)
endif()

include_directories(
    ${PROJECT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/image
    ${CMAKE_CURRENT_SOURCE_DIR}/process
    ${CMAKE_CURRENT_SOURCE_DIR}/transfer
    ${CMAKE_CURRENT_SOURCE_DIR}/utils
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/Eigen
    ${CMAKE_CURRENT_SOURCE_DIR}/stb
    )

add_library(ImageView STATIC ${SRC_FILE})
# add_library(ImageView SHARED ${SRC_FILE})
