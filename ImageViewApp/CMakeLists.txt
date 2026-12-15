cmake_minimum_required(VERSION 3.16)

# Version is inherited from the top-level project(), which parses
# app/version.h; do not pin a second version number here.
project(ImageViewApp LANGUAGES CXX)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/config.cmake)
set(TARGET ImageViewApp)

#set(CMAKE_BUILD_TYPE "Debug")
#set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Super resolution, restore, batch watermark and SDR<->HDR all run through the
# out-of-process GPU plugin now. The sources stay in app/ so the ImGui panels
# and the job classes keep living next to the modes they serve.
FILE(GLOB SRC_FILE CONFIGURE_DEPENDS "app/*.cpp")

set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../ImageViewLib)
set(ImGuiLibDir ${CMAKE_CURRENT_SOURCE_DIR}/imgui)
set(UiToolsDir ${CMAKE_CURRENT_SOURCE_DIR}/uitools)
set(ThirdPartyDir ${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty)

# GLFW is the windowing backend for the Dear ImGui OpenGL3 UI. The image
# processing GPU module (ImageGL) moved to imagegl-plugin, so the app now links
# GLFW directly instead of getting it transitively through ImageGL.
set(GLFW_DIR ${ThirdPartyDir}/glfw)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${GLFW_DIR} ${CMAKE_CURRENT_BINARY_DIR}/glfw EXCLUDE_FROM_ALL)

# ---- Dear ImGui include paths ----
# Core imgui (submodule)
include_directories(${ImGuiLibDir})
include_directories(${ImGuiLibDir}/backends)
include_directories(${ImGuiLibDir}/misc)
include_directories(${ImGuiLibDir}/misc/cpp)
# GLFW (needed by imgui_impl_glfw.h)
include_directories(${ThirdPartyDir}/glfw/include)
# UI tools (standalone ImGui widgets, extracted from submodule)
include_directories(${UiToolsDir})
include_directories(${UiToolsDir}/imGuiFileDialog)
include_directories(${UiToolsDir}/imGuiFileDialog/dirent)
# stb headers come from the shared submodule (ImageViewLib/io/stb) instead of a
# plugin-local copy, so the app and ImageViewLib always agree on one version.
include_directories(${ImageViewLibDir}/io/stb)
include_directories(${UiToolsDir}/ImGuiFD)
include_directories(${UiToolsDir}/imGuiNotify)
include_directories(${UiToolsDir}/imgInspect)
include_directories(${UiToolsDir}/memoryEditor)
include_directories(${UiToolsDir}/textEditor)
include_directories(${UiToolsDir}/zoomableImage)

# ---- Image plugin SDK (out-of-process C ABI) ----
# Header-only interface target from the image-plugin-sdk submodule. The app's
# plugin host code includes <imageplugin/...> and links this target.
set(ImagePluginSdkDir ${CMAKE_CURRENT_SOURCE_DIR}/plugins/image-plugin-sdk)
add_subdirectory(${ImagePluginSdkDir} ${CMAKE_CURRENT_BINARY_DIR}/image-plugin-sdk EXCLUDE_FROM_ALL)

# Optional imagegl_plugin.dll to stage next to the app for local testing. Set to
# the build output of the imagegl-plugin repo, e.g.
#   -DIMAGEVIEWER_PLUGIN_DLL=D:/.../imagegl-plugin/build/Release/imagegl_plugin.dll
# Staging is a developer convenience only: the plugin and its license are
# released by the plugin repo and are never copied into the portable package.
set(IMAGEVIEWER_PLUGIN_DLL "" CACHE FILEPATH
    "imagegl_plugin.dll to stage under <app>/plugins/imagegl (local testing only)")

# ---- Out-of-process plugin host: two third-party repositories ---------------
# Both halves come from their own repositories, pinned as submodules:
#   plugins/ivplugin-client   imageplugin_runtime: host.h implementation + client API
#   plugins/ivplugin-host     ivplugin-host (sandbox exe) + ivplugin-bench
# They are pointed at this tree's SDK and client checkouts so nothing is cloned
# twice, and the target names are the ones the app already links and packages
# (imageplugin_runtime, ivplugin-host).
set(IVPLUGIN_SDK_DIR    ${ImagePluginSdkDir})
set(IVPLUGIN_CLIENT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/plugins/ivplugin-client)

add_subdirectory(${IVPLUGIN_CLIENT_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}/ivplugin-client EXCLUDE_FROM_ALL)
# The runtime is consumed both by the app and by the plugin benchmark, which
# moved to the host repository together with the sandbox.
target_compile_definitions(imageplugin_runtime PRIVATE IVPLUGIN_USE_EXTERNAL_LOG)
target_include_directories(imageplugin_runtime PRIVATE ${ImageViewLibDir}/utils)
include_directories(${IVPLUGIN_CLIENT_DIR}/include)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/plugins/ivplugin-host
    # Distinct from the executable's output path below: on Unix-like hosts the
    # binary is named "ivplugin-host" with no suffix, so using that name for the
    # subdirectory's binary dir makes the linker open a directory.
    ${CMAKE_CURRENT_BINARY_DIR}/ivplugin-host-build)
# ivplugin-host: the sandbox the client spawns by file name from the app
# directory, and ivplugin-bench (EXCLUDE_FROM_ALL, diagnostic only). Both target
# names come from the host repository unchanged.
#
# The sandbox target lives in a subdirectory now, so pin its output next to the
# application binary: the client resolves it as <app dir>/ivplugin-host[.exe]
# unless IMAGEVIEWER_PLUGIN_SANDBOX points elsewhere, and a dev run from the
# build tree must find it without packaging first.
if(TARGET ivplugin-host)
    set_target_properties(ivplugin-host PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endif()
# ivplugin-bench shares imageplugin_runtime with the app, and that library is
# built with IVPLUGIN_USE_EXTERNAL_LOG, so the benchmark resolves LOGI/LOGE
# against the app's log sink as well. Standalone builds of the host repository
# keep the stderr shim and need nothing here.
if(TARGET ivplugin-bench)
    target_link_libraries(ivplugin-bench PRIVATE ImageView)
endif()
# ImageViewLib
include_directories(${ImageViewLibDir}/image)
include_directories(${ImageViewLibDir}/utils)
include_directories(${ImageViewLibDir}/process)
include_directories(${ImageViewLibDir}/io)
include_directories(${ImageViewLibDir}/common)
include_directories(${ImageViewLibDir})
link_directories(${ImageViewLibDir})

# ---- Inline imgui OBJECT library ----
# (NOT in submodule dir — per submodule-cmake-pitfall rule)
file(GLOB_RECURSE IMGUI_SRC
    ${ImGuiLibDir}/*.cpp
    ${ImGuiLibDir}/*.h
    ${UiToolsDir}/*.cpp
    ${UiToolsDir}/*.h
)

# Exclude examples, docs from imgui submodule
list(FILTER IMGUI_SRC EXCLUDE REGEX "/examples/")
list(FILTER IMGUI_SRC EXCLUDE REGEX "/docs/")

# Exclude platform-inappropriate backends
if(WIN32)
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_win32\\.")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_glut\\.")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_sdl")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_allegro")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_android")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_osx")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_metal")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_dx")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_vulkan")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_wgpu")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_null")
else()
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_win32\\.")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_dx")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_metal")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_osx")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_glut\\.")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_android\\.")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_allegro")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_vulkan")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_wgpu")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_null")
    list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_impl_sdl")
endif()

# Exclude freetype (pulled in by GLOB_RECURSE from misc/)
list(FILTER IMGUI_SRC EXCLUDE REGEX "imgui_freetype\\.")
# Exclude tools in misc/fonts/ (have their own main)
list(FILTER IMGUI_SRC EXCLUDE REGEX "misc/fonts/")

if(APPLE)
    # uitools/ImGuiFD is a vendored third party (no local edits allowed). Its
    # directory-listing helper has an `#ifdef __linux__ ... #else struct _stat`
    # branch; macOS defines __unix__ but not __linux__, so it would compile the
    # MSVC-only `_stat`/`struct _stat` names. Mapping the identifier at compile
    # time keeps the vendored file byte-for-byte untouched.
    set_source_files_properties(
        ${UiToolsDir}/ImGuiFD/ImGuiFDNative.cpp
        PROPERTIES COMPILE_OPTIONS "-D_stat=stat")
endif()

add_library(imgui OBJECT ${IMGUI_SRC})

# ---- ImageViewApp executable ----
add_executable(${TARGET} ${SRC_FILE})

# Only the commit hash is injected: the version numbers come from app/version.h
# itself, so a build from any checkout reports the version it was cut from.
target_compile_definitions(${TARGET} PRIVATE
    IMAGEVIEWER_GIT_COMMIT="${IMAGEVIEWER_GIT_COMMIT}")

# PUBLIC headers and C++17 requirement for the out-of-process plugin contract.
target_link_libraries(${TARGET} PRIVATE ImagePluginSdk imageplugin_runtime)

if(IMAGEVIEWER_PLUGIN_DLL AND EXISTS "${IMAGEVIEWER_PLUGIN_DLL}")
    add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:${TARGET}>/plugins/imagegl"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${IMAGEVIEWER_PLUGIN_DLL}"
            "$<TARGET_FILE_DIR:${TARGET}>/plugins/imagegl/imagegl_plugin.dll"
        COMMENT "Staging imagegl_plugin.dll")
endif()

# The imagegl plugin checks a licchk-signed license file next to its DLL and
# refuses every INVOKE without one (falling back to the CPU path). Point this at
# the issued imagegl_plugin.lic so a locally staged plugin works. Both the DLL
# and the license are published by the imagegl-plugin repo; the portable package
# deliberately carries neither.
set(IMAGEVIEWER_PLUGIN_LICENSE "" CACHE FILEPATH
    "imagegl_plugin.lic to stage next to the plugin DLL")
if(IMAGEVIEWER_PLUGIN_LICENSE AND EXISTS "${IMAGEVIEWER_PLUGIN_LICENSE}")
    add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:${TARGET}>/plugins/imagegl"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${IMAGEVIEWER_PLUGIN_LICENSE}"
            "$<TARGET_FILE_DIR:${TARGET}>/plugins/imagegl/imagegl_plugin.lic"
        COMMENT "Staging imagegl_plugin.lic")
endif()

# Platform-specific libraries
if(WIN32)
    target_link_libraries(${TARGET} PRIVATE ImageView glfw opengl32 gdi32 dwmapi $<TARGET_OBJECTS:imgui>)
    set_target_properties(${TARGET} PROPERTIES WIN32_EXECUTABLE ON)
    if(MSVC)
        # GUI subsystem, but the program defines main() rather than WinMain().
        target_link_options(${TARGET} PRIVATE /ENTRY:mainCRTStartup)
    endif()
    if(MINGW)
        # Statically link MinGW runtime (GCC-only options; meaningless and
        # warning-producing on MSVC builds, including ARM64).
        target_link_options(${TARGET} PRIVATE
            -static-libgcc
            -static-libstdc++
            -static
        )
    endif()

    # Package name carries the version and the target architecture, so two
    # releases never produce the same archive name and users can tell builds
    # apart after downloading.
    if(CMAKE_GENERATOR_PLATFORM MATCHES "ARM64")
        set(WIN_PACKAGE_NAME "ImageViewer-${ImageViewer_VERSION}-win-arm64-portable")
    else()
        set(WIN_PACKAGE_NAME "ImageViewer-${ImageViewer_VERSION}-win64-portable")
    endif()

    add_custom_target(package_ImageViewApp_portable
        COMMAND ${CMAKE_COMMAND}
            -DAPP_EXE=$<TARGET_FILE:${TARGET}>
            -DOUTPUT_ROOT=${CMAKE_BINARY_DIR}/dist
            -DPACKAGE_NAME=${WIN_PACKAGE_NAME}
            -DRESOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/res
            -DUTILS_EXES="$<TARGET_FILE:formattrans>|$<TARGET_FILE:scale>|$<TARGET_FILE:rotate>|$<TARGET_FILE:imgproc>|$<TARGET_FILE:ivplugin-host>"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/../cmake/package.cmake
        DEPENDS ${TARGET} formattrans scale rotate imgproc ivplugin-host
        COMMENT "Package ImageViewApp portable green package"
    )
elseif(APPLE)
    find_package(OpenGL REQUIRED)
    target_link_libraries(${TARGET} PRIVATE ImageView glfw OpenGL::GL $<TARGET_OBJECTS:imgui>)
    # OpenGL is deprecated on macOS but still functional (3.2 Core); silence the
    # per-use deprecation diagnostics so they do not drown the real warnings.
    target_compile_definitions(${TARGET} PRIVATE GL_SILENCE_DEPRECATION)

    # Build the sandbox together with the app so the dev .app is self-contained:
    # the bundle staging below copies it into Contents/MacOS.
    add_dependencies(${TARGET} ivplugin-host)

    set_target_properties(${TARGET} PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME "ImageViewer"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.openmediasource.imageviewer"
        MACOSX_BUNDLE_BUNDLE_NAME "ImageViewer"
        MACOSX_BUNDLE_BUNDLE_VERSION ${ImageViewer_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${ImageViewer_VERSION}
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/res/macos/Info.plist.in)

    # Stage translations and the sandbox into the bundle. ResourceDir() resolves
    # to Contents/Resources and the plugin client probes next to the executable,
    # so a freshly built .app behaves like the packaged one.
    file(GLOB MACOS_LANG_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/res/*.lang)
    add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${MACOS_LANG_FILES}
            "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:ivplugin-host>
            "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/MacOS/ivplugin-host"
        COMMENT "Staging macOS bundle resources")

    # macOS package: the .app bundle plus the CLI tools at the archive root.
    # Only single-architecture builds are supported (arm64 or x86_64).
    if(CMAKE_OSX_ARCHITECTURES)
        list(LENGTH CMAKE_OSX_ARCHITECTURES MACOS_ARCH_COUNT)
        if(MACOS_ARCH_COUNT GREATER 1)
            message(FATAL_ERROR
                "macOS builds are single-architecture: build arm64 and x86_64 "
                "separately instead of CMAKE_OSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}")
        endif()
        set(MACOS_ARCH_LIST "${CMAKE_OSX_ARCHITECTURES}")
    else()
        set(MACOS_ARCH_LIST "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    if(MACOS_ARCH_LIST MATCHES "^(arm64|aarch64)$")
        set(MACOS_ARCH_NAME "arm64")
    else()
        set(MACOS_ARCH_NAME "x64")
    endif()
    set(MACOS_PACKAGE_NAME
        "ImageViewer-${ImageViewer_VERSION}-macos-${MACOS_ARCH_NAME}-portable")

    # Cross builds (osxcross on Linux) sign with rcodesign instead of Apple's
    # codesign; pass the override through to the packaging script when present.
    set(MACOS_CODESIGN_ARGS "")
    if(CODESIGN_EXECUTABLE)
        list(APPEND MACOS_CODESIGN_ARGS
            "-DCODESIGN_EXECUTABLE=${CODESIGN_EXECUTABLE}")
    endif()
    if(CODESIGN_ARGS)
        list(APPEND MACOS_CODESIGN_ARGS "-DCODESIGN_ARGS=${CODESIGN_ARGS}")
    endif()

    # ivplugin-host is already inside Contents/MacOS (staged above); only the
    # CLI tools are added to the archive root.
    add_custom_target(package_ImageViewApp_portable
        COMMAND ${CMAKE_COMMAND}
            -DAPP_EXE=$<TARGET_FILE:${TARGET}>
            -DAPP_BUNDLE=$<TARGET_BUNDLE_DIR:${TARGET}>
            -DOUTPUT_ROOT=${CMAKE_BINARY_DIR}/dist
            -DPACKAGE_NAME=${MACOS_PACKAGE_NAME}
            -DPACKAGE_FORMAT=zip
            # macOS links system dylibs/frameworks; nothing to harvest, and the
            # host objdump of a cross build cannot read Mach-O imports.
            -DRESOLVE_RUNTIME_DEPS=OFF
            ${MACOS_CODESIGN_ARGS}
            -DUTILS_EXES="$<TARGET_FILE:formattrans>|$<TARGET_FILE:scale>|$<TARGET_FILE:rotate>|$<TARGET_FILE:imgproc>"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/../cmake/package.cmake
        DEPENDS ${TARGET} formattrans scale rotate imgproc ivplugin-host
        COMMENT "Package ImageViewer macOS .app bundle"
    )
elseif(UNIX)
    find_package(OpenGL REQUIRED)
    target_link_libraries(${TARGET} PRIVATE ImageView glfw OpenGL::GL $<TARGET_OBJECTS:imgui>)

    # Package name carries the version and the target architecture (native and
    # cross builds alike: a toolchain file setting CMAKE_SYSTEM_PROCESSOR
    # controls the cross case, e.g. aarch64 → linux-arm64).
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|ARM64)$")
        set(LINUX_PACKAGE_NAME "ImageViewer-${ImageViewer_VERSION}-linux-arm64-portable")
    else()
        set(LINUX_PACKAGE_NAME "ImageViewer-${ImageViewer_VERSION}-linux-x64-portable")
    endif()

    add_custom_target(package_ImageViewApp_portable
        COMMAND ${CMAKE_COMMAND}
            -DAPP_EXE=$<TARGET_FILE:${TARGET}>
            -DOUTPUT_ROOT=${CMAKE_BINARY_DIR}/dist
            -DPACKAGE_NAME=${LINUX_PACKAGE_NAME}
            -DPACKAGE_FORMAT=gnutar
            -DRESOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/res
            -DUTILS_EXES="$<TARGET_FILE:formattrans>|$<TARGET_FILE:scale>|$<TARGET_FILE:rotate>|$<TARGET_FILE:imgproc>|$<TARGET_FILE:ivplugin-host>"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/../cmake/package.cmake
        DEPENDS ${TARGET} formattrans scale rotate imgproc ivplugin-host
        COMMENT "Package ImageViewApp portable package"
    )
endif()
