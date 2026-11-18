cmake_minimum_required(VERSION 3.16)

project(ImageViewer)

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
# webp/heif/tinytiff targets resolve to <prefix>/Release, so an empty build
# type makes make/ninja fail with "No rule to make target
# .../Release/lib/libwebp.a". Default to Release when no type was given.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING
        "Choose the type of build: Debug Release RelWithDebInfo MinSizeRel" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        Debug Release RelWithDebInfo MinSizeRel)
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
