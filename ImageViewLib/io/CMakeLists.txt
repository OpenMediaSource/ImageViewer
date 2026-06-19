
project(ImageIO)

cmake_minimum_required(VERSION 3.10)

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
        add_subdirectory(libwebp EXCLUDE_FROM_ALL)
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

file(GLOB_RECURSE SRC_FILE
    ${CMAKE_CURRENT_SOURCE_DIR}/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
)

# Exclude bundled third-party sources from ImageIO
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libheif")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/libheif/.*")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libwebp")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/libwebp/.*")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/glfw")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/glfw/.*")
endif()

add_library(ImageIO OBJECT ${SRC_FILE} )

if(WebP_FOUND)
    target_compile_definitions(ImageIO PRIVATE HAS_LIBWEBP)
    if(WebP_INCLUDE_DIRS)
        target_include_directories(ImageIO PRIVATE ${WebP_INCLUDE_DIRS})
    endif()
    set(WebP_FOUND ${WebP_FOUND} PARENT_SCOPE)
    set(WebP_LIBRARIES ${WebP_LIBRARIES} PARENT_SCOPE)
    set(WebP_INCLUDE_DIRS ${WebP_INCLUDE_DIRS} PARENT_SCOPE)
endif()

#add_library(ImageIO STATIC ${SRC_FILE})
# add_library(ImageIO SHARED ${SRC_FILE})
