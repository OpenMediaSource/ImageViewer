
project(ImageViewLib)

cmake_minimum_required(VERSION 3.16)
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
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # AppleClang / Clang: -fpermissive is GCC-only. Keep the warnings on but
    # do not promote them to errors so one strict-mode diagnostic in vendored
    # or legacy code does not block the whole build.
    message(STATUS "Clang compiler")
    add_compile_options(-Wall -Wextra -fPIC)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    message(STATUS "MSVC compiler")
    add_compile_options(/W3 /WX)
    # Runtime library: the top-level CMakeLists selects the static MSVC CRT
    # (MultiThreaded/MultiThreadedDebug) for every target. Do not override it
    # per target or per config; external libraries are configured with the
    # same setting in ImageViewLib/io/CMakeLists.txt.
    # Source files are UTF-8 encoded (Chinese comments) — without this MSVC
    # assumes the system ANSI code page and emits C4819 (an error under /WX).
    add_compile_options(/utf-8)
    #disable some msvc warinig
    # 4251: dll-interface warning from third-party headers (LibRaw/giflib)
    add_compile_options(/wd4018 /wd4244 /wd4806 /wd4996 /wd4251)
    #disable unsafe function warning
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
    # Prevent <windows.h> from pulling in legacy winsock.h (conflicts with
    # winsock2.h via libraw) and from defining min/max macros.
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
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

add_library(ImageView STATIC ${SRC_FILE} $<TARGET_OBJECTS:ImageIO>)

# ---- libwebp linkage ----
# The `webp` INTERFACE target (io/CMakeLists.txt) carries HAS_LIBWEBP, the
# install include dir and the webp_build ordering.
if(TARGET webp)
    target_link_libraries(ImageView PRIVATE webp)
endif()

# ---- libwebp demux linkage ----
# ImageIO is an OBJECT library, so its PRIVATE link deps do not flow through
# $<TARGET_OBJECTS:ImageIO>. imagewebp.cpp calls WebPDemux*, so ImageView (and
# therefore the final executable) must link the demuxer archive too.
if(TARGET webpdemux)
    target_link_libraries(ImageView PRIVATE webpdemux)
endif()

# ---- TinyTIFF linkage ----
# Same rule as webp/heif: ImageIO is an OBJECT library, so its PRIVATE link
# dependencies do NOT flow through $<TARGET_OBJECTS:ImageIO> — a static
# archive only records symbol references, it does not carry them. ImageView
# must link the archive itself via the `tinytiff` static target (which also
# carries the include dirs and TINYTIFF_STATIC_DEFINE).
if(TARGET tinytiff)
    target_link_libraries(ImageView PRIVATE tinytiff)
endif()

# ---- libheif linkage ----
# The `heif` INTERFACE target (io/CMakeLists.txt) carries the include dirs,
# HAS_LIBHEIF/LIBHEIF_STATIC_BUILD definitions and the heif_build ordering.
if(TARGET heif)
    target_link_libraries(ImageView PRIVATE heif)
endif()

# ---- LibRaw linkage ----
if(LibRaw_FOUND)
    target_compile_definitions(ImageView PRIVATE HAS_LIBRAW LIBRAW_NODLL)
    target_link_libraries(ImageView PRIVATE ${LibRaw_LIBRARIES})
endif()

# add_library(ImageView SHARED ${SRC_FILE})
