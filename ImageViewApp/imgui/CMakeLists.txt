cmake_minimum_required(VERSION 3.16)

project(IMGui VERSION 1.0.0 LANGUAGES CXX)
set(TARGET ImageGui)

set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

FILE(GLOB_RECURSE SRC_FILE "*.cpp")

# Exclude platform-inappropriate backends
if(WIN32)
    list(FILTER SRC_FILE EXCLUDE REGEX "imgui_impl_glfw\\.cpp")
    list(FILTER SRC_FILE EXCLUDE REGEX "imgui_impl_glfw\\.h")
else()
    list(FILTER SRC_FILE EXCLUDE REGEX "imgui_impl_win32\\.cpp")
    list(FILTER SRC_FILE EXCLUDE REGEX "imgui_impl_win32\\.h")
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/misc)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/backend)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/imgInspect)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/imGuiFD)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/memoryEditor)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/textEditor)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/zoomableImage)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/imGuiFileDialog)

add_library(imgui OBJECT ${SRC_FILE})
