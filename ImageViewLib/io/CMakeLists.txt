
project(ImageIO)

cmake_minimum_required(VERSION 3.16)

#set(CMAKE_BUILD_TYPE Debug)
#set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---- libwebp integration ----
option(WITH_LIBWEBP "Enable WebP read/write support via libwebp" ON)

if(WITH_LIBWEBP)
    find_package(WebP QUIET)
    if(WebP_FOUND)
        if(TARGET WebP::webp)
            set(WebP_LIBRARIES WebP::webp)
            get_target_property(WebP_INCLUDE_DIRS WebP::webp INTERFACE_INCLUDE_DIRECTORIES)
        elseif(TARGET webp)
            set(WebP_LIBRARIES webp)
            get_target_property(WebP_INCLUDE_DIRS webp INTERFACE_INCLUDE_DIRECTORIES)
        endif()
        message(STATUS "WebP support: ENABLED (system libwebp)")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libwebp/CMakeLists.txt")
        # Suppress CLI tools and extras — we only need the webp library
        set(WEBP_BUILD_ANIM_UTILS OFF CACHE BOOL "" FORCE)
        set(WEBP_BUILD_CWEBP OFF CACHE BOOL "" FORCE)
        set(WEBP_BUILD_DWEBP OFF CACHE BOOL "" FORCE)
        set(WEBP_BUILD_GIF2WEBP OFF CACHE BOOL "" FORCE)
        set(WEBP_BUILD_IMG2WEBP OFF CACHE BOOL "" FORCE)
        set(WEBP_BUILD_VWEBP OFF CACHE BOOL "" FORCE)
        set(WEBP_BUILD_WEBPINFO OFF CACHE BOOL "" FORCE)
        set(WEBP_BUILD_LIBWEBPMUX OFF CACHE BOOL "" FORCE)
        set(WEBP_BUILD_WEBPMUX OFF CACHE BOOL "" FORCE)
        set(WEBP_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
        # MinGW GCC may lack full AVX2 intrinsic support needed by libwebp SIMD
        if(MINGW)
            set(WEBP_ENABLE_SIMD OFF CACHE BOOL "" FORCE)
        endif()
        add_subdirectory(libwebp EXCLUDE_FROM_ALL)
        if(MSVC AND TARGET webp)
            # Bundled third-party code is not held to the project's /WX bar.
            target_compile_options(webp PRIVATE /WX-)
        endif()
        set(WebP_FOUND TRUE)
        set(WebP_LIBRARIES webp)
        set(WebP_INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/libwebp/src)
        message(STATUS "WebP support: ENABLED (bundled libwebp)")
    else()
        message(STATUS "WebP support: DISABLED — install libwebp or initialize ImageViewLib/io/libwebp")
    endif()
endif()

# ---- libheif integration (bundled submodule) ----
# libheif 1.23 requires C++20 (std::ranges, map::contains, <=>, etc.)
# Only enable if compiler supports it.
option(WITH_LIBHEIF "Enable HEIF/AVIF support via bundled libheif (requires GCC>=10)" OFF)

if(WITH_LIBHEIF AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libheif/CMakeLists.txt")
    # Must have C++20 for libheif
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-std=c++20" COMPILER_SUPPORTS_CXX20)
    if(NOT COMPILER_SUPPORTS_CXX20)
        check_cxx_compiler_flag("-std=c++2a" COMPILER_SUPPORTS_CXX2A)
    endif()

    if(COMPILER_SUPPORTS_CXX20 OR COMPILER_SUPPORTS_CXX2A)
        if(${CMAKE_VERSION} VERSION_GREATER_EQUAL "3.16.3")
            # Suppress unwanted libheif sub-projects
            set(WITH_EXAMPLES OFF CACHE BOOL "" FORCE)
            set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
            set(ENABLE_PLUGIN_LOADING OFF CACHE BOOL "" FORCE)
            # libheif needs C++20 — save and restore parent C++ standard
            set(CMAKE_CXX_STANDARD 20)
            add_subdirectory(libheif EXCLUDE_FROM_ALL)
            set_property(TARGET heif PROPERTY FOLDER "third-party")
            message(STATUS "HEIF/AVIF support: ENABLED (bundled libheif)")
        else()
            message(STATUS "HEIF/AVIF support: DISABLED — CMake >= 3.16.3 needed")
        endif()
    else()
        message(STATUS "HEIF/AVIF support: DISABLED — C++20 compiler required (GCC >= 10)")
    endif()
else()
    if(NOT WITH_LIBHEIF)
        message(STATUS "HEIF/AVIF support: DISABLED (WITH_LIBHEIF=OFF)")
    endif()
endif()

# ---- LibRaw integration ----
# LibRaw removed CMake support in 2014 (per README.cmake) — no CMakeLists.txt
# in the submodule, so build logic must be inlined here.
option(WITH_LIBRAW "Enable camera RAW support via LibRaw" ON)

if(WITH_LIBRAW)
    find_package(LibRaw QUIET)
    if(LibRaw_FOUND)
        if(TARGET LibRaw::raw)
            set(LibRaw_LIBRARIES LibRaw::raw)
            get_target_property(LibRaw_INCLUDE_DIRS LibRaw::raw INTERFACE_INCLUDE_DIRECTORIES)
        elseif(TARGET libraw)
            set(LibRaw_LIBRARIES libraw)
            get_target_property(LibRaw_INCLUDE_DIRS libraw INTERFACE_INCLUDE_DIRECTORIES)
        endif()
        message(STATUS "LibRaw support: ENABLED (system LibRaw)")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libraw/src")
        file(GLOB_RECURSE LIBRAW_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/libraw/src/*.cpp)
        list(FILTER LIBRAW_SOURCES EXCLUDE REGEX ".*rawspeed3_capi_test\\.cpp$")
        # *_ph.cpp are placeholder stubs for builds without postprocessing;
        # they duplicate symbols provided by the real sources we compile.
        list(FILTER LIBRAW_SOURCES EXCLUDE REGEX ".*_ph\\.cpp$")
        add_library(raw STATIC ${LIBRAW_SOURCES})
        target_include_directories(raw PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/libraw)
        # LIBRAW_NODLL: we build LibRaw as a static library, so its export
        # macros must not expand to __declspec(dllimport).
        target_compile_definitions(raw PRIVATE LIBRAW_NODLL LIBRAW_NOTHREADS _USE_MATH_DEFINES)
        if(MSVC)
            # Bundled third-party code is not held to the project's /WX bar.
            target_compile_options(raw PRIVATE /WX-)
        endif()
        if(WIN32)
            target_link_libraries(raw PUBLIC ws2_32)
        endif()
        set(LibRaw_FOUND TRUE)
        set(LibRaw_LIBRARIES raw)
        set(LibRaw_INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/libraw)
        message(STATUS "LibRaw support: ENABLED (bundled LibRaw)")
    else()
        message(STATUS "LibRaw support: DISABLED -- install LibRaw or initialize ImageViewLib/io/libraw")
    endif()
else()
    message(STATUS "LibRaw support: DISABLED (WITH_LIBRAW=OFF)")
endif()

# ---- giflib integration ----
option(WITH_GIFLIB "Enable GIF read/write support via giflib" ON)

if(WITH_GIFLIB AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/giflib/gif_lib.h")
    # Collect giflib sources (exclude tool executables)
    set(GIFLIB_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/giflib/dgif_lib.c
        ${CMAKE_CURRENT_SOURCE_DIR}/giflib/egif_lib.c
        ${CMAKE_CURRENT_SOURCE_DIR}/giflib/gif_err.c
        ${CMAKE_CURRENT_SOURCE_DIR}/giflib/gifalloc.c
        # gif_font.c (text-drawing helpers) is intentionally omitted: unused,
        # and it references strtok_r which MSVC does not provide.
        ${CMAKE_CURRENT_SOURCE_DIR}/giflib/gif_hash.c
        ${CMAKE_CURRENT_SOURCE_DIR}/giflib/quantize.c
        ${CMAKE_CURRENT_SOURCE_DIR}/giflib/openbsd-reallocarray.c
    )
    set(GIFLIB_INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/giflib)
    message(STATUS "GIF support: ENABLED (bundled giflib)")
else()
    message(STATUS "GIF support: DISABLED")
endif()

# ---- TinyTIFF generated headers ----
# tinytiff_export.h (generate_export_header) and tinytiff_version.h
# (configure_file) are normally produced by TinyTIFF's CMakeLists.txt.
# Since we compile tinytiff sources inline (avoiding add_subdirectory,
# which requires CMake 3.23+), we generate these two headers ourselves.
set(TINYTIFF_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/tinytiff_gen)

# tinytiff_export.h — static build, no dllexport/dllimport needed
file(WRITE ${TINYTIFF_GEN_DIR}/tinytiff_export.h
"#ifndef TINYTIFF_EXPORT_H
#define TINYTIFF_EXPORT_H
#define TINYTIFF_EXPORT
#define TINYTIFF_NO_EXPORT
#endif
")

# tinytiff_version.h — configure from the .in template in the submodule
set(TINYTIFF_GITVERSION "bundled")
string(TIMESTAMP TINYTIFF_COMPILETIME "%Y-%m-%d %H:%M:%S")
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/tinytiff/src/tinytiff_version.h.in
    ${TINYTIFF_GEN_DIR}/tinytiff_version.h
)

file(GLOB_RECURSE SRC_FILE
    ${CMAKE_CURRENT_SOURCE_DIR}/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
)

# Exclude the bundled giflib directory from the globbed sources: it contains
# CLI tool .c files that define main(). The curated library sources are
# appended explicitly below.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/giflib")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/giflib/.*")
endif()

# Add the curated giflib library sources
if(WITH_GIFLIB)
    list(APPEND SRC_FILE ${GIFLIB_SOURCES})
endif()

# Exclude bundled third-party sources from ImageIO
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libheif")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/libheif/.*")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libwebp")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/libwebp/.*")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libraw")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/libraw/.*")
endif()

# Exclude tinytiff tests (they pull in libtiff dependency)
list(FILTER SRC_FILE EXCLUDE REGEX ".*/tinytiff/tests/.*")

# fortify_shims.c provides the GNU fortify stubs for MinGW and the close()
# shim that giflib needs on MSVC, so keep it on every Windows toolchain
# (the _chk stubs and the close() shim are guarded per compiler inside).
if(NOT WIN32)
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/fortify_shims\\.")
endif()

# Bundled third-party sources are not held to the project's warnings-as-errors
# bar (their own warnings are outside our control).
if(MSVC)
    set(THIRDPARTY_SRCS ${GIFLIB_SOURCES})
    foreach(_src ${SRC_FILE})
        if(_src MATCHES ".*/tinytiff/.*")
            list(APPEND THIRDPARTY_SRCS ${_src})
        endif()
    endforeach()
    if(THIRDPARTY_SRCS)
        set_source_files_properties(${THIRDPARTY_SRCS} PROPERTIES COMPILE_OPTIONS "/WX-")
    endif()
endif()

add_library(ImageIO OBJECT ${SRC_FILE} )

target_include_directories(ImageIO PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/tinytiff/src
    ${TINYTIFF_GEN_DIR}
)

if(WITH_GIFLIB)
    target_include_directories(ImageIO PRIVATE ${GIFLIB_INCLUDE_DIRS})
endif()

if(WebP_FOUND)
    target_compile_definitions(ImageIO PRIVATE HAS_LIBWEBP)
    if(WebP_INCLUDE_DIRS)
        target_include_directories(ImageIO PRIVATE ${WebP_INCLUDE_DIRS})
    endif()
    set(WebP_FOUND ${WebP_FOUND} PARENT_SCOPE)
    set(WebP_LIBRARIES ${WebP_LIBRARIES} PARENT_SCOPE)
    set(WebP_INCLUDE_DIRS ${WebP_INCLUDE_DIRS} PARENT_SCOPE)
endif()

if(LibRaw_FOUND)
    # LIBRAW_NODLL must match the static `raw` target: consumers of the LibRaw
    # headers must not treat the API as __declspec(dllimport).
    target_compile_definitions(ImageIO PRIVATE HAS_LIBRAW LIBRAW_NODLL)
    if(LibRaw_INCLUDE_DIRS)
        target_include_directories(ImageIO PRIVATE ${LibRaw_INCLUDE_DIRS})
    endif()
    set(LibRaw_FOUND ${LibRaw_FOUND} PARENT_SCOPE)
    set(LibRaw_LIBRARIES ${LibRaw_LIBRARIES} PARENT_SCOPE)
    set(LibRaw_INCLUDE_DIRS ${LibRaw_INCLUDE_DIRS} PARENT_SCOPE)
endif()

#add_library(ImageIO STATIC ${SRC_FILE})
# add_library(ImageIO SHARED ${SRC_FILE})
