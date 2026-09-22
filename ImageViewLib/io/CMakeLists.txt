
project(ImageIO)

cmake_minimum_required(VERSION 3.16)

#set(CMAKE_BUILD_TYPE Debug)
#set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---- libwebp integration (bundled submodule, two-stage static build) ----
option(WITH_LIBWEBP "Enable WebP read/write support via libwebp" ON)

if(WITH_LIBWEBP)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libwebp/CMakeLists.txt")
        # --- Stage 1: build the submodule as a standalone static library.
        # The external build runs in its own CMake scope, so it does not
        # inherit this project's /W3 /WX and no CACHE FORCE options leak into
        # the main configure.
        include(ExternalProject)

        set(WEBP_SOURCE_DIR  ${CMAKE_CURRENT_SOURCE_DIR}/libwebp)
        set(WEBP_BUILD_DIR   ${CMAKE_CURRENT_BINARY_DIR}/libwebp-build)
        set(WEBP_INSTALL_DIR ${CMAKE_CURRENT_BINARY_DIR}/libwebp-install)

        set(WEBP_CMAKE_ARGS
            -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
            -DBUILD_SHARED_LIBS=OFF
            -DWEBP_LINK_STATIC=ON
            # Suppress CLI tools and extras — we only need the webp library
            -DWEBP_BUILD_ANIM_UTILS=OFF
            -DWEBP_BUILD_CWEBP=OFF
            -DWEBP_BUILD_DWEBP=OFF
            -DWEBP_BUILD_GIF2WEBP=OFF
            -DWEBP_BUILD_IMG2WEBP=OFF
            -DWEBP_BUILD_VWEBP=OFF
            -DWEBP_BUILD_WEBPINFO=OFF
            -DWEBP_BUILD_LIBWEBPMUX=OFF
            -DWEBP_BUILD_WEBPMUX=OFF
            -DWEBP_BUILD_EXTRAS=OFF)
        # MinGW GCC may lack full AVX2 intrinsic support needed by libwebp SIMD
        if(MINGW)
            list(APPEND WEBP_CMAKE_ARGS -DWEBP_ENABLE_SIMD=OFF)
        endif()

        ExternalProject_Add(webp_build
            SOURCE_DIR ${WEBP_SOURCE_DIR}
            BINARY_DIR ${WEBP_BUILD_DIR}
            CMAKE_ARGS ${WEBP_CMAKE_ARGS}
            # Build ALL (not just --target webp): the install rules reference
            # webpdecoder/webpdemux too (INSTALLED_LIBRARIES), so the install
            # step fails if those archives are missing. The tools are all OFF,
            # so ALL only adds those two small libraries.
            BUILD_COMMAND ${CMAKE_COMMAND} --build . --config $<CONFIG>
            INSTALL_COMMAND ${CMAKE_COMMAND} --install . --config $<CONFIG> --prefix ${WEBP_INSTALL_DIR}/$<CONFIG>
            BUILD_ALWAYS OFF
        )
        set_property(TARGET webp_build PROPERTY FOLDER "third-party")

        # --- Stage 2: link the produced static libraries.
        # `webp` links `sharpyuv` PUBLIC (libwebp/CMakeLists.txt:433), so both
        # archives are required at consumer link time. libwebp overrides
        # CMAKE_STATIC_LIBRARY_PREFIX to "lib" for MSVC (libwebp/CMakeLists.txt:
        # 177-183), so the artifacts are always libwebp/libsharpyuv — hardcode
        # the prefix instead of the (main-project) CMAKE_STATIC_LIBRARY_PREFIX.
        # The artifacts only exist after webp_build runs — paths are recorded
        # now and the build order is enforced via the webp -> webp_build
        # dependency. Each config installs into its own subdirectory so
        # multi-config generators (VS) never mix Debug/Release CRT variants.
        set(WEBP_ARCHIVE_NAME     libwebp${CMAKE_STATIC_LIBRARY_SUFFIX})
        set(SHARPYUV_ARCHIVE_NAME libsharpyuv${CMAKE_STATIC_LIBRARY_SUFFIX})

        add_library(sharpyuv_static STATIC IMPORTED GLOBAL)
        add_library(webp_static STATIC IMPORTED GLOBAL)
        foreach(_cfg Debug Release RelWithDebInfo MinSizeRel)
            string(TOUPPER "${_cfg}" _cfgU)
            set_target_properties(sharpyuv_static PROPERTIES
                IMPORTED_LOCATION_${_cfgU} "${WEBP_INSTALL_DIR}/${_cfg}/lib/${SHARPYUV_ARCHIVE_NAME}")
            set_target_properties(webp_static PROPERTIES
                IMPORTED_LOCATION_${_cfgU} "${WEBP_INSTALL_DIR}/${_cfg}/lib/${WEBP_ARCHIVE_NAME}")
        endforeach()
        # Any other config maps to the Release artifacts as a fallback.
        set_target_properties(sharpyuv_static PROPERTIES
            IMPORTED_LOCATION "${WEBP_INSTALL_DIR}/Release/lib/${SHARPYUV_ARCHIVE_NAME}")
        set_target_properties(webp_static PROPERTIES
            IMPORTED_LOCATION "${WEBP_INSTALL_DIR}/Release/lib/${WEBP_ARCHIVE_NAME}"
            INTERFACE_INCLUDE_DIRECTORIES ${WEBP_INSTALL_DIR}/$<CONFIG>/include
            INTERFACE_COMPILE_DEFINITIONS HAS_LIBWEBP
            INTERFACE_LINK_LIBRARIES sharpyuv_static)
        if(NOT WIN32)
            find_package(Threads QUIET)
            # WEBP_USE_THREAD builds on pthreads for non-Windows
            set_property(TARGET webp_static APPEND PROPERTY
                INTERFACE_LINK_LIBRARIES Threads::Threads)
        endif()

        # Keep the public target name `webp` so downstream link logic is
        # unchanged; the INTERFACE wrapper carries the dependency on the
        # standalone build.
        add_library(webp INTERFACE)
        target_link_libraries(webp INTERFACE webp_static)
        add_dependencies(webp webp_build)

        message(STATUS "WebP support: ENABLED (bundled libwebp, static)")
    else()
        message(STATUS "WebP support: DISABLED — initialize ImageViewLib/io/libwebp (git submodule update --init ImageViewLib/io/libwebp)")
    endif()
endif()

# ---- libheif integration (bundled submodule, two-stage static build) ----
# libheif 1.23 requires C++20 (std::ranges, map::contains, <=>, etc.)
# Only enable if compiler supports it.
option(WITH_LIBHEIF "Enable HEIF/AVIF support via bundled libheif (requires GCC>=10)" OFF)

if(WITH_LIBHEIF AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libheif/CMakeLists.txt")
    # Must have C++20 for libheif
    include(CheckCXXCompilerFlag)
    if(MSVC)
        # cl.exe does not accept -std=c++20, and the project's global /WX
        # turns the resulting D9002 warning into an error, so the flag probe
        # below can never succeed — gate on the compiler version instead.
        # MSVC has had C++20 since VS 16.11 (cl 19.28).
        if(MSVC_VERSION GREATER_EQUAL 1928)
            set(COMPILER_SUPPORTS_CXX20 TRUE)
        endif()
    else()
        check_cxx_compiler_flag("-std=c++20" COMPILER_SUPPORTS_CXX20)
        if(NOT COMPILER_SUPPORTS_CXX20)
            check_cxx_compiler_flag("-std=c++2a" COMPILER_SUPPORTS_CXX2A)
        endif()
    endif()

    if(COMPILER_SUPPORTS_CXX20 OR COMPILER_SUPPORTS_CXX2A)
        if(${CMAKE_VERSION} VERSION_GREATER_EQUAL "3.16.3")
            # --- Stage 1: build the submodule as a standalone static library.
            # The external build runs in its own CMake scope, so it does not
            # inherit this project's /W3 /WX, CMAKE_CXX_STANDARD or
            # BUILD_SHARED_LIBS — libheif sets its own C++20 standard and
            # warning flags (libheif/CMakeLists.txt).
            include(ExternalProject)

            set(LIBHEIF_SOURCE_DIR  ${CMAKE_CURRENT_SOURCE_DIR}/libheif)
            set(LIBHEIF_BUILD_DIR   ${CMAKE_CURRENT_BINARY_DIR}/libheif-build)
            set(LIBHEIF_INSTALL_DIR ${CMAKE_CURRENT_BINARY_DIR}/libheif-install)
            # Upstream unconditionally defines LIBHEIF_EXPORTS (PUBLIC), which
            # would decorate the API with dllexport even for a static build —
            # LIBHEIF_STATIC_BUILD keeps LIBHEIF_API empty there too.
            if(MSVC)
                set(LIBHEIF_STATIC_DEF "/DLIBHEIF_STATIC_BUILD")
            else()
                set(LIBHEIF_STATIC_DEF "-DLIBHEIF_STATIC_BUILD")
            endif()

            ExternalProject_Add(heif_build
                SOURCE_DIR ${LIBHEIF_SOURCE_DIR}
                BINARY_DIR ${LIBHEIF_BUILD_DIR}
                CMAKE_ARGS
                    -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
                    -DBUILD_SHARED_LIBS=OFF
                    -DWITH_EXAMPLES=OFF
                    -DBUILD_TESTING=OFF
                    -DENABLE_PLUGIN_LOADING=OFF
                    -DBUILD_DOCUMENTATION=OFF
                    -DWITH_GDK_PIXBUF=OFF
                    -DWITH_FUZZERS=OFF
                    -DCMAKE_CXX_FLAGS=${LIBHEIF_STATIC_DEF}
                # Only the library itself — skip heifio/examples/etc.
                BUILD_COMMAND ${CMAKE_COMMAND} --build . --config $<CONFIG> --target heif
                INSTALL_COMMAND ${CMAKE_COMMAND} --install . --config $<CONFIG> --prefix ${LIBHEIF_INSTALL_DIR}/$<CONFIG>
                BUILD_ALWAYS OFF
            )
            set_property(TARGET heif_build PROPERTY FOLDER "third-party")

            # --- Stage 2: link the produced static library.
            # Install layout: <prefix>/<config>/include/libheif/*.h
            # (heif_version.h included) + <prefix>/<config>/lib/heif.lib. Each
            # config gets its own subdirectory so multi-config generators (VS)
            # never mix Debug/Release CRT variants. The artifact only exists
            # after heif_build runs — the path is recorded now and the
            # ordering is enforced via the heif -> heif_build dependency.
            set(LIBHEIF_ARCHIVE_NAME ${CMAKE_STATIC_LIBRARY_PREFIX}heif${CMAKE_STATIC_LIBRARY_SUFFIX})

            add_library(heif_static STATIC IMPORTED GLOBAL)
            foreach(_cfg Debug Release RelWithDebInfo MinSizeRel)
                string(TOUPPER "${_cfg}" _cfgU)
                set_target_properties(heif_static PROPERTIES
                    IMPORTED_LOCATION_${_cfgU} "${LIBHEIF_INSTALL_DIR}/${_cfg}/lib/${LIBHEIF_ARCHIVE_NAME}")
            endforeach()
            # Any other config maps to the Release artifacts as a fallback.
            set_target_properties(heif_static PROPERTIES
                IMPORTED_LOCATION "${LIBHEIF_INSTALL_DIR}/Release/lib/${LIBHEIF_ARCHIVE_NAME}"
                INTERFACE_INCLUDE_DIRECTORIES ${LIBHEIF_INSTALL_DIR}/$<CONFIG>/include
                INTERFACE_COMPILE_DEFINITIONS LIBHEIF_STATIC_BUILD)

            # Keep the public target name `heif` so downstream link logic is
            # unchanged; the INTERFACE wrapper carries the dependency on the
            # standalone build and the HAS_LIBHEIF switch.
            add_library(heif INTERFACE)
            target_link_libraries(heif INTERFACE heif_static)
            add_dependencies(heif heif_build)
            target_compile_definitions(heif INTERFACE HAS_LIBHEIF)

            message(STATUS "HEIF/AVIF support: ENABLED (bundled libheif, static)")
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
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libraw/src")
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
        message(STATUS "LibRaw support: DISABLED -- initialize ImageViewLib/io/libraw (git submodule update --init ImageViewLib/io/libraw)")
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

if(TARGET webp)
    # HAS_LIBWEBP and the install include dir come in via the webp INTERFACE
    # target (usage requirements apply to OBJECT libraries too), and linking
    # enforces the webp_build -> ImageIO build order.
    target_link_libraries(ImageIO PRIVATE webp)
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

if(TARGET heif)
    # imageheif.cpp is compiled inside this OBJECT library; linking the heif
    # INTERFACE target pulls in the install include dir, HAS_LIBHEIF and
    # LIBHEIF_STATIC_BUILD (usage requirements apply to OBJECT libraries too),
    # and enforces the heif_build -> ImageIO build order.
    target_link_libraries(ImageIO PRIVATE heif)
endif()

#add_library(ImageIO STATIC ${SRC_FILE})
# add_library(ImageIO SHARED ${SRC_FILE})
