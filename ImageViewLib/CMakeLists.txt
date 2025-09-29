
project(ImageViewLib)

cmake_minimum_required(VERSION 3.10)
include(${PROJECT_SOURCE_DIR}/../config.cmake)

#set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 11)


if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(STATUS "GCC compiler")
    add_compile_options(-Wall -Wextra -fPIC -fpermissive)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    message(STATUS "MSVC compiler")
    add_compile_options(/W4 /WX)
    add_compile_options(/MD)
else()
    message(STATUS "Other compiler")
endif()


aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)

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
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
include_directories(${PROJECT_SOURCE_DIR})

add_library(ImageView STATIC ${SRC_FILE})
# add_library(ImageView SHARED ${SRC_FILE})
