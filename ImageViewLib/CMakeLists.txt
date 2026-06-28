
project(ImageViewLib)

cmake_minimum_required(VERSION 3.10)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/config.cmake)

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

file(GLOB SRC_FILE CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/image/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/process/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stb/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/utils/*.cpp
    )

include_directories(
    ${PROJECT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/image
    ${CMAKE_CURRENT_SOURCE_DIR}/process
    ${CMAKE_CURRENT_SOURCE_DIR}/utils
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/Eigen
    ${CMAKE_CURRENT_SOURCE_DIR}/io
    )

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/io)

# OpenGL module (uses glad2 generated sources + GLFW submodule)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/opengl)

add_library(ImageView STATIC ${SRC_FILE} $<TARGET_OBJECTS:ImageIO>)
target_link_libraries(ImageView PUBLIC ImageGL)

# ---- libwebp linkage ----
if(WebP_FOUND)
    target_compile_definitions(ImageView PRIVATE HAS_LIBWEBP)
    target_link_libraries(ImageView PRIVATE ${WebP_LIBRARIES})
endif()

# ---- libheif linkage ----
if(TARGET heif)
    target_include_directories(ImageView PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/io/libheif/libheif
        ${CMAKE_CURRENT_SOURCE_DIR}/io/libheif/libheif/api)
    target_compile_definitions(ImageView PRIVATE HAS_LIBHEIF)
    target_link_libraries(ImageView PRIVATE heif)
endif()

# ---- LibRaw linkage ----
if(LibRaw_FOUND)
    target_compile_definitions(ImageView PRIVATE HAS_LIBRAW)
    target_link_libraries(ImageView PRIVATE ${LibRaw_LIBRARIES})
endif()

# add_library(ImageView SHARED ${SRC_FILE})
