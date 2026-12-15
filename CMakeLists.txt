cmake_minimum_required(VERSION 3.16)

# ---- Product version ----
# ImageViewApp/app/version.h is the single source of truth. Parse it here so the
# CMake project version, the portable package name and the binary version string
# can never drift apart again (they used to be four independent numbers:
# version.h, ImageViewApp's project(), the package file name and the git tag).
set(IMAGEVIEWER_VERSION_HEADER
    ${CMAKE_CURRENT_SOURCE_DIR}/ImageViewApp/app/version.h)
if(NOT EXISTS "${IMAGEVIEWER_VERSION_HEADER}")
    message(FATAL_ERROR "Version header not found: ${IMAGEVIEWER_VERSION_HEADER}")
endif()
file(READ "${IMAGEVIEWER_VERSION_HEADER}" IMAGEVIEWER_VERSION_H_CONTENT)
foreach(COMPONENT MAJOR MINOR PATCH)
    string(REGEX MATCH
        "define[ \t]+IMAGEVIEWER_VERSION_${COMPONENT}[ \t]+([0-9]+)"
        IMAGEVIEWER_VERSION_MATCH "${IMAGEVIEWER_VERSION_H_CONTENT}")
    if(NOT IMAGEVIEWER_VERSION_MATCH)
        message(FATAL_ERROR
            "IMAGEVIEWER_VERSION_${COMPONENT} missing from version.h")
    endif()
    set(IMAGEVIEWER_VERSION_${COMPONENT} "${CMAKE_MATCH_1}")
endforeach()
unset(IMAGEVIEWER_VERSION_MATCH)
unset(IMAGEVIEWER_VERSION_H_CONTENT)

project(ImageViewer
    VERSION ${IMAGEVIEWER_VERSION_MAJOR}.${IMAGEVIEWER_VERSION_MINOR}.${IMAGEVIEWER_VERSION_PATCH}
    LANGUAGES C CXX)

# Short commit hash for the About box / window title, so a user report always
# says which build it came from. Empty when .git is absent (exported tarball).
set(IMAGEVIEWER_GIT_COMMIT "unknown")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
    execute_process(
        COMMAND git rev-parse --short HEAD
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        OUTPUT_VARIABLE IMAGEVIEWER_GIT_COMMIT
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE IMAGEVIEWER_GIT_RESULT)
    if(NOT IMAGEVIEWER_GIT_RESULT EQUAL 0 OR NOT IMAGEVIEWER_GIT_COMMIT)
        set(IMAGEVIEWER_GIT_COMMIT "unknown")
    endif()
endif()
message(STATUS "ImageViewer version: ${ImageViewer_VERSION} (${IMAGEVIEWER_GIT_COMMIT})")

# Windows portable builds use the static MSVC CRT (/MT, /MTd for Debug), so
# no VC++ Redistributable or app-local MSVCP140/VCRUNTIME140 DLLs are needed.
# Set before any targets are created; ExternalProjects are configured
# separately and get the same setting in ImageViewLib/io/CMakeLists.txt.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

enable_testing()

# Required by libwebp (>= Windows Vista)
if(WIN32)
    add_compile_definitions(_WIN32_WINNT=0x0601)
endif()

# Single-config generators (MinGW Makefiles, Ninja, Unix Makefiles) leave
# $<CONFIG> empty when CMAKE_BUILD_TYPE is unset. The bundled third-party
# ExternalProjects install into <prefix>/$<CONFIG>, while the imported
# webp/heif targets resolve to <prefix>/Release, so an empty build
# type makes make/ninja fail with "No rule to make target
# .../Release/lib/libwebp.a". Default to Release when no type was given.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING
        "Choose the type of build: Debug Release RelWithDebInfo MinSizeRel" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        Debug Release RelWithDebInfo MinSizeRel)
endif()

# ---- macOS defaults ----
# arm64 requires a 10.15+ (practically 11.0) deployment target; without one
# the linker assumes 10.13 and clang errors out on arm64. Keep it overridable
# from the command line for older Intel targets.
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING
        "Minimum macOS version" FORCE)
endif()

# ---- MSVC global settings (apply to every target) ----
if(MSVC)
    # Sources are UTF-8 (Chinese comments); interpret them as such instead of
    # the system code page. Keep <windows.h> from defining min/max macros and
    # from pulling legacy winsock.h.
    add_compile_options(/utf-8)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
endif()
#set(CMAKE_BUILD_TYPE "Debug")
#set(CMAKE_BUILD_TYPE Release)

set(ImageViewLibDir ${PROJECT_SOURCE_DIR}/ImageViewLib)
set(ImageViewUtilsDir ${PROJECT_SOURCE_DIR}/ImageViewUtils)
set(ImageViewTestDir ${PROJECT_SOURCE_DIR}/ImageViewTest)
set(ImageViewAppDir ${PROJECT_SOURCE_DIR}/ImageViewApp)

add_subdirectory(${ImageViewLibDir})
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  add_subdirectory(${ImageViewAppDir})
  add_subdirectory(${ImageViewUtilsDir})
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_subdirectory(${ImageViewAppDir})
  add_subdirectory(${ImageViewUtilsDir})
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  add_subdirectory(${ImageViewAppDir})
  add_subdirectory(${ImageViewUtilsDir})
else()
    message(STATUS "Other system")
endif()
add_subdirectory(${ImageViewTestDir})

#set(ImageViewRes ${PROJECT_SOURCE_DIR}/resource/testImage)
#add_custom_target(TestTask
#  COMMAND ImageViewUtils/formattrans -i ${ImageViewRes}/test_rgb24.rgb --is 640x480@RGB24 --os 640x480@NV12 -o test_nv12.yuv
#  COMMAND ImageViewUtils/formattrans -i ${ImageViewRes}/test_nv12.yuv --is 640x480@NV12 --os 640x480@BGRA  -o test_bgra.rgb --pic test_bgra.bmp
#  COMMAND ImageViewUtils/formattrans -i ${ImageViewRes}/test_bmp.bmp --is 800x500@BMP -o test_bgr24.rgb
#  COMMAND ImageViewUtils/formattrans -i ${ImageViewRes}/test_nv12.yuv --is 640x480@NV12 --os 640x480@RGB24  -o test_rgb24.rgb --pic test_rgb24.ppm
#  COMMAND ImageViewUtils/formattrans -i ${ImageViewRes}/test_ppm.ppm --is 640x480@PPM -o test_rgb24.rgb
#  COMMAND ImageViewUtils/formattrans -i ${ImageViewRes}/test_nv12.yuv --is 640x480@NV12 --os 640x480@RGB24  -o test_rgb24.rgb --pic test_rgb24.jpg
#  WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
#)
# add_subdirectory(${ImageViewTestDir})
