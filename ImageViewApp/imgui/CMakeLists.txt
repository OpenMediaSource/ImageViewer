cmake_minimum_required(VERSION 3.16)

project(IMGui VERSION 1.0.0 LANGUAGES CXX)
set(TARGET ImageGui)

set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

#option(USE_WIN32_OPENGL "Use WIN32 Platform and OpenGL renderer" ON)
#if(USE_WIN32_OPENGL)
#FILE(GLOB SRC_FILE_BACKEND "backend/imgui_impl_win32.cpp""backend/imgui_impl_opengl3.cpp")
#endif()
FILE(GLOB_RECURSE SRC_FILE "*.cpp")

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/misc)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/backend)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/imgInspect)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/imGuiFD)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/memoryEditor)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/textEditor)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/zoomableImage)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/plugins/imGuiFileDialog)

add_library(imgui OBJECT ${SRC_FILE})


