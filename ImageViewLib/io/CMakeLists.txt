
project(ImageIO)

cmake_minimum_required(VERSION 3.16)

#set(CMAKE_BUILD_TYPE Debug)
#set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---- Cross-compilation support for the bundled ExternalProjects ----
# ExternalProject_Add configures each child build with a fresh CMake instance
# that does NOT inherit the parent's toolchain: without an explicit
# -DCMAKE_TOOLCHAIN_FILE the external libraries below (libwebp, libde265,
# aom, libheif) would be built for the HOST architecture and fail
# to link against the cross-compiled targets. CMAKE_SYSTEM_PROCESSOR is
# passed alongside so children that dispatch on it (aom's SIMD paths) see the
# cross target even if the toolchain file omits the variable.
#
# The toolchain path MUST be absolute: a relative CMAKE_TOOLCHAIN_FILE only
# resolves for the parent configure (run from the directory that was current
# on the command line), whereas each child runs its cmake with its own build
# directory as CWD and would fail with "Could not find toolchain file".
# Normalize against the top-level source dir, which matches the documented
# invocation (cmake -S . -B build-arm64
# -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake from the repo root).
set(EP_TOOLCHAIN_ARGS "")
if(CMAKE_TOOLCHAIN_FILE)
    set(_ep_toolchain_file "${CMAKE_TOOLCHAIN_FILE}")
    if(NOT IS_ABSOLUTE "${_ep_toolchain_file}")
        get_filename_component(_ep_toolchain_file
            "${CMAKE_SOURCE_DIR}/${CMAKE_TOOLCHAIN_FILE}" ABSOLUTE)
        if(NOT EXISTS "${_ep_toolchain_file}")
            message(FATAL_ERROR
                "CMAKE_TOOLCHAIN_FILE '${CMAKE_TOOLCHAIN_FILE}' was not found "
                "under ${CMAKE_SOURCE_DIR}. Pass an absolute path, or invoke "
                "cmake from the top-level source directory.")
        endif()
    endif()
    list(APPEND EP_TOOLCHAIN_ARGS
        "-DCMAKE_TOOLCHAIN_FILE=${_ep_toolchain_file}"
        "-DCMAKE_SYSTEM_PROCESSOR=${CMAKE_SYSTEM_PROCESSOR}")
endif()

# ExternalProject children do not inherit the parent's MSVC runtime choice.
# Match the top-level static CRT (/MT, /MTd for Debug). Children may declare a
# low cmake_minimum_required() where CMP0091 defaults to OLD and would
# silently ignore CMAKE_MSVC_RUNTIME_LIBRARY; force the policy to NEW for
# every child so the abstraction is honored regardless of its minimum.
set(EP_MSVC_RUNTIME_ARGS "")
if(MSVC)
    list(APPEND EP_MSVC_RUNTIME_ARGS
        "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded$<$<CONFIG:Debug>:Debug>"
        "-DCMAKE_POLICY_DEFAULT_CMP0091=NEW")
endif()

# macOS: ExternalProject children do not inherit the parent's SDK selection, so
# a cross-SDK parent would link host-only archives. Forward the architecture,
# deployment target and sysroot so the third-party static libs are built for the
# same Mach-O target as the main binary.
set(EP_APPLE_ARGS "")
if(APPLE)
    if(CMAKE_OSX_ARCHITECTURES)
        list(APPEND EP_APPLE_ARGS
            "-DCMAKE_OSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}")
        # CMAKE_OSX_ARCHITECTURES only changes the compiler target. Children
        # that dispatch on CMAKE_SYSTEM_PROCESSOR (aom) still see the host
        # architecture unless it is forwarded explicitly, so an x86_64 cross
        # build on an arm64 runner would try to compile ARM NEON sources.
        list(LENGTH CMAKE_OSX_ARCHITECTURES _ep_apple_arch_count)
        if(_ep_apple_arch_count EQUAL 1)
            list(APPEND EP_APPLE_ARGS
                "-DCMAKE_SYSTEM_PROCESSOR=${CMAKE_OSX_ARCHITECTURES}")
        endif()
    endif()
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
        list(APPEND EP_APPLE_ARGS
            "-DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()
    if(CMAKE_OSX_SYSROOT)
        list(APPEND EP_APPLE_ARGS "-DCMAKE_OSX_SYSROOT=${CMAKE_OSX_SYSROOT}")
    endif()
endif()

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
            CMAKE_ARGS ${WEBP_CMAKE_ARGS} ${EP_TOOLCHAIN_ARGS} ${EP_MSVC_RUNTIME_ARGS} ${EP_APPLE_ARGS}
            # Build ALL (not just --target webp): the install rules reference
            # webpdecoder/webpdemux too (INSTALLED_LIBRARIES), so the install
            # step fails if those archives are missing. The tools are all OFF,
            # so ALL only adds those two small libraries.
            BUILD_COMMAND ${CMAKE_COMMAND} --build . --config $<CONFIG>
            INSTALL_COMMAND ${CMAKE_COMMAND} --install . --config $<CONFIG> --prefix ${WEBP_INSTALL_DIR}/$<CONFIG>
            BUILD_ALWAYS OFF
            # Ninja validates the whole link graph up front. Without these
            # byproducts the consumer link edge fails with
            # "missing and no known rule to make it" (Linux/Windows use
            # Makefiles or VS, which tolerate missing producers).
            BUILD_BYPRODUCTS
                ${WEBP_INSTALL_DIR}/$<CONFIG>/lib/libwebp${CMAKE_STATIC_LIBRARY_SUFFIX}
                ${WEBP_INSTALL_DIR}/$<CONFIG>/lib/libsharpyuv${CMAKE_STATIC_LIBRARY_SUFFIX}
                ${WEBP_INSTALL_DIR}/$<CONFIG>/lib/libwebpdemux${CMAKE_STATIC_LIBRARY_SUFFIX}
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
        set(WEBPDEMUX_ARCHIVE_NAME libwebpdemux${CMAKE_STATIC_LIBRARY_SUFFIX})

        add_library(sharpyuv_static STATIC IMPORTED GLOBAL)
        add_library(webp_static STATIC IMPORTED GLOBAL)
        add_library(webpdemux_static STATIC IMPORTED GLOBAL)
        foreach(_cfg Debug Release RelWithDebInfo MinSizeRel)
            string(TOUPPER "${_cfg}" _cfgU)
            set_target_properties(sharpyuv_static PROPERTIES
                IMPORTED_LOCATION_${_cfgU} "${WEBP_INSTALL_DIR}/${_cfg}/lib/${SHARPYUV_ARCHIVE_NAME}")
            set_target_properties(webp_static PROPERTIES
                IMPORTED_LOCATION_${_cfgU} "${WEBP_INSTALL_DIR}/${_cfg}/lib/${WEBP_ARCHIVE_NAME}")
            set_target_properties(webpdemux_static PROPERTIES
                IMPORTED_LOCATION_${_cfgU} "${WEBP_INSTALL_DIR}/${_cfg}/lib/${WEBPDEMUX_ARCHIVE_NAME}")
        endforeach()
        # Any other config maps to the Release artifacts as a fallback.
        set_target_properties(sharpyuv_static PROPERTIES
            IMPORTED_LOCATION "${WEBP_INSTALL_DIR}/Release/lib/${SHARPYUV_ARCHIVE_NAME}")
        set_target_properties(webp_static PROPERTIES
            IMPORTED_LOCATION "${WEBP_INSTALL_DIR}/Release/lib/${WEBP_ARCHIVE_NAME}"
            INTERFACE_INCLUDE_DIRECTORIES ${WEBP_INSTALL_DIR}/$<CONFIG>/include
            INTERFACE_COMPILE_DEFINITIONS HAS_LIBWEBP
            INTERFACE_LINK_LIBRARIES sharpyuv_static)
        set_target_properties(webpdemux_static PROPERTIES
            IMPORTED_LOCATION "${WEBP_INSTALL_DIR}/Release/lib/${WEBPDEMUX_ARCHIVE_NAME}"
            INTERFACE_INCLUDE_DIRECTORIES ${WEBP_INSTALL_DIR}/$<CONFIG>/include
            INTERFACE_COMPILE_DEFINITIONS HAS_LIBWEBP
            INTERFACE_LINK_LIBRARIES webp_static)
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

        # webpdemux is only needed for reading container chunks (EXIF/XMP).
        # The standalone build installs it alongside libwebp (WEBP_BUILD_LIBWEBPMUX
        # is OFF but the demuxer is part of INSTALLED_LIBRARIES).
        add_library(webpdemux INTERFACE)
        target_link_libraries(webpdemux INTERFACE webpdemux_static)
        add_dependencies(webpdemux webp_build)

        message(STATUS "WebP support: ENABLED (bundled libwebp, static)")
    else()
        message(STATUS "WebP support: DISABLED — initialize ImageViewLib/io/libwebp (git submodule update --init ImageViewLib/io/libwebp)")
    endif()
endif()

# ---- libheif integration (bundled submodule, two-stage static build) ----
# libheif 1.23 requires C++20 (std::ranges, map::contains, <=>, etc.)
# Only enable if compiler supports it.
option(WITH_LIBHEIF "Enable HEIF/AVIF support via bundled libheif (requires GCC>=10)" ON)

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

            # --- Stage 0: build libheif's decoders as standalone static libs.
            # libde265 supplies HEVC (HEIC), aom supplies AV1 (decode+encode).
            # They are handed to libheif's own find_package() via single-value
            # cache hints, and their archives are linked by the final consumers
            # through heif_static (a static archive only records symbol
            # references, it does not carry its dependencies).
            set(HEIF_CODEC_INSTALL_DIR ${CMAKE_CURRENT_BINARY_DIR}/heif-codecs-install)
            set(DE265_SOURCE_DIR  ${CMAKE_CURRENT_SOURCE_DIR}/libde265)
            set(DE265_BUILD_DIR   ${CMAKE_CURRENT_BINARY_DIR}/libde265-build)
            set(DE265_INSTALL_DIR ${HEIF_CODEC_INSTALL_DIR}/libde265)
            set(AOM_SOURCE_DIR    ${CMAKE_CURRENT_SOURCE_DIR}/aom)
            set(AOM_BUILD_DIR     ${CMAKE_CURRENT_BINARY_DIR}/aom-build)
            set(AOM_INSTALL_DIR   ${HEIF_CODEC_INSTALL_DIR}/aom)

            set(HEIF_CODEC_DEPENDS "")

            if(EXISTS "${DE265_SOURCE_DIR}/CMakeLists.txt")
                ExternalProject_Add(de265_build
                    SOURCE_DIR ${DE265_SOURCE_DIR}
                    BINARY_DIR ${DE265_BUILD_DIR}
                    CMAKE_ARGS
                        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
                        -DBUILD_SHARED_LIBS=OFF
                        -DENABLE_SDL=OFF
                        # The library always contains the decoder; these flags
                        # only gate the bundled CLI tools.
                        -DENABLE_DECODER=OFF
                        -DENABLE_ENCODER=OFF
                        -DENABLE_SHERLOCK265=OFF
                        -DENABLE_INTERNAL_DEVELOPMENT_TOOLS=OFF
                        ${EP_TOOLCHAIN_ARGS}
                        ${EP_MSVC_RUNTIME_ARGS}
                        ${EP_APPLE_ARGS}
                    BUILD_COMMAND ${CMAKE_COMMAND} --build . --config $<CONFIG> --target de265
                    INSTALL_COMMAND ${CMAKE_COMMAND} --install . --config $<CONFIG> --prefix ${DE265_INSTALL_DIR}/$<CONFIG>
                    BUILD_ALWAYS OFF
                    # See webp_build: Ninja needs the produced archive declared.
                    BUILD_BYPRODUCTS
                        ${DE265_INSTALL_DIR}/$<CONFIG>/lib/libde265${CMAKE_STATIC_LIBRARY_SUFFIX}
                )
                set_property(TARGET de265_build PROPERTY FOLDER "third-party")
                # libde265 forces library PREFIX "lib" on WIN32, so the
                # artifact is libde265.lib on every Windows toolchain.
                set(DE265_ARCHIVE_NAME libde265${CMAKE_STATIC_LIBRARY_SUFFIX})
                list(APPEND HEIF_CODEC_DEPENDS de265_build)
            else()
                message(STATUS "libheif: libde265 submodule missing — HEIC decode unavailable (git submodule update --init ImageViewLib/io/libde265)")
            endif()

            if(EXISTS "${AOM_SOURCE_DIR}/CMakeLists.txt")
                set(AOM_CMAKE_ARGS
                    -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
                    -DBUILD_SHARED_LIBS=OFF
                    # Only the codec library — skip apps/examples/tools/tests
                    # and the bundled libwebm (the library itself does not
                    # need it).
                    -DENABLE_APPS=OFF
                    -DENABLE_EXAMPLES=OFF
                    -DENABLE_TOOLS=OFF
                    -DENABLE_TESTS=OFF
                    -DENABLE_DOCS=OFF
                    -DCONFIG_WEBM_IO=0)
                # aom needs yasm/nasm for x86 assembly; without one, fall back
                # to the officially supported generic (pure C, no SIMD) build.
                # ARM64 NEON is pure intrinsics and needs no external
                # assembler, so the generic fallback must never trigger there
                # (it would silently disable SIMD). Guard on the TARGET
                # processor — a cross toolchain sets CMAKE_SYSTEM_PROCESSOR to
                # the cross target (e.g. aarch64), even on an x86 host; on
                # Apple the target is CMAKE_OSX_ARCHITECTURES because
                # CMAKE_SYSTEM_PROCESSOR stays the host architecture.
                set(_aom_target_processor "${CMAKE_SYSTEM_PROCESSOR}")
                if(APPLE AND CMAKE_OSX_ARCHITECTURES)
                    set(_aom_target_processor "${CMAKE_OSX_ARCHITECTURES}")
                endif()
                if(_aom_target_processor MATCHES "^(x86_64|AMD64|amd64|i[3-6]86)$")
                    find_program(AOM_YASM_EXECUTABLE yasm)
                    find_program(AOM_NASM_EXECUTABLE nasm)
                    if(AOM_YASM_EXECUTABLE)
                        # aom prefers yasm by default — nothing to pass.
                    elseif(AOM_NASM_EXECUTABLE)
                        list(APPEND AOM_CMAKE_ARGS -DENABLE_NASM=ON)
                    else()
                        list(APPEND AOM_CMAKE_ARGS -DAOM_TARGET_CPU=generic)
                        message(STATUS "aom: no yasm/nasm found — building with AOM_TARGET_CPU=generic (no SIMD)")
                    endif()
                endif()
                # aom generates its RTCD sources with Perl. Fall back to the
                # perl bundled with Git for Windows when no system perl is on
                # PATH (find_program via git.exe's sibling usr/bin).
                find_program(AOM_PERL_EXECUTABLE perl)
                if(NOT AOM_PERL_EXECUTABLE)
                    find_program(AOM_GIT_EXECUTABLE git)
                    if(AOM_GIT_EXECUTABLE)
                        get_filename_component(_aom_git_dir "${AOM_GIT_EXECUTABLE}" DIRECTORY)
                        get_filename_component(_aom_git_dir "${_aom_git_dir}" DIRECTORY)
                        if(EXISTS "${_aom_git_dir}/usr/bin/perl.exe")
                            set(AOM_PERL_EXECUTABLE "${_aom_git_dir}/usr/bin/perl.exe")
                        endif()
                    endif()
                    if(NOT AOM_PERL_EXECUTABLE)
                        foreach(_aom_git_dir "$ENV{ProgramFiles}/Git" "C:/Program Files/Git")
                            if(EXISTS "${_aom_git_dir}/usr/bin/perl.exe")
                                set(AOM_PERL_EXECUTABLE "${_aom_git_dir}/usr/bin/perl.exe")
                                break()
                            endif()
                        endforeach()
                    endif()
                endif()
                if(AOM_PERL_EXECUTABLE)
                    list(APPEND AOM_CMAKE_ARGS "-DPERL_EXECUTABLE=${AOM_PERL_EXECUTABLE}")
                else()
                    message(WARNING "aom: no perl found — the aom build requires one (Git for Windows bundles it)")
                endif()

                if(MSVC)
                    set(AOM_ARCHIVE_NAME aom${CMAKE_STATIC_LIBRARY_SUFFIX})
                else()
                    set(AOM_ARCHIVE_NAME libaom${CMAKE_STATIC_LIBRARY_SUFFIX})
                endif()

                ExternalProject_Add(aom_build
                    SOURCE_DIR ${AOM_SOURCE_DIR}
                    BINARY_DIR ${AOM_BUILD_DIR}
                    CMAKE_ARGS ${AOM_CMAKE_ARGS} ${EP_TOOLCHAIN_ARGS} ${EP_MSVC_RUNTIME_ARGS} ${EP_APPLE_ARGS}
                    # aom_pc generates aom.pc, which the install rules copy —
                    # it must be built alongside the aom library itself.
                    BUILD_COMMAND ${CMAKE_COMMAND} --build . --config $<CONFIG> --target aom aom_pc
                    INSTALL_COMMAND ${CMAKE_COMMAND} --install . --config $<CONFIG> --prefix ${AOM_INSTALL_DIR}/$<CONFIG>
                    BUILD_ALWAYS OFF
                    # See webp_build: Ninja needs the produced archive declared.
                    BUILD_BYPRODUCTS
                        ${AOM_INSTALL_DIR}/$<CONFIG>/lib/${AOM_ARCHIVE_NAME}
                )
                set_property(TARGET aom_build PROPERTY FOLDER "third-party")
                list(APPEND HEIF_CODEC_DEPENDS aom_build)
            else()
                message(STATUS "libheif: aom submodule missing — AVIF decode unavailable (git submodule update --init ImageViewLib/io/aom)")
            endif()

            # Hand the codec installs to libheif's own find_package() via
            # single-value cache hints: heif's Find modules honor preset
            # <PKG>_INCLUDE_DIR/<PKG>_LIBRARY, which sidesteps the semicolon
            # pitfalls of passing a list-valued CMAKE_PREFIX_PATH through
            # ExternalProject. The inner build only compiles heif.lib (never
            # links), so the recorded lib path is just a hint; final consumers
            # link the per-config IMPORTED targets declared below. The hints
            # must follow the active configuration because each config has its
            # own install prefix.
            set(HEIF_CODEC_CMAKE_ARGS "")
            if(TARGET de265_build)
                list(APPEND HEIF_CODEC_CMAKE_ARGS
                    "-DLIBDE265_INCLUDE_DIR=${DE265_INSTALL_DIR}/$<CONFIG>/include"
                    "-DLIBDE265_LIBRARY=${DE265_INSTALL_DIR}/$<CONFIG>/lib/${DE265_ARCHIVE_NAME}")
            endif()
            if(TARGET aom_build)
                list(APPEND HEIF_CODEC_CMAKE_ARGS
                    "-DAOM_INCLUDE_DIR=${AOM_INSTALL_DIR}/$<CONFIG>/include"
                    "-DAOM_LIBRARY=${AOM_INSTALL_DIR}/$<CONFIG>/lib/${AOM_ARCHIVE_NAME}")
            endif()

            # de265.h decorates its API with __declspec(dllimport) on Windows
            # unless LIBDE265_STATIC_BUILD is defined; we link the static
            # archive, so the definition must reach libheif's own de265 plugin
            # translation unit (which includes de265.h) or the link fails with
            # unresolved __imp_de265_* symbols.
            if(MSVC)
                set(DE265_STATIC_DEF "/DLIBDE265_STATIC_BUILD")
            else()
                set(DE265_STATIC_DEF "-DLIBDE265_STATIC_BUILD")
            endif()
            set(LIBHEIF_CXX_FLAGS "${LIBHEIF_STATIC_DEF}")
            if(TARGET de265_build)
                string(APPEND LIBHEIF_CXX_FLAGS " ${DE265_STATIC_DEF}")
            endif()

            set(LIBHEIF_ARCHIVE_NAME ${CMAKE_STATIC_LIBRARY_PREFIX}heif${CMAKE_STATIC_LIBRARY_SUFFIX})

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
                    -DCMAKE_CXX_FLAGS=${LIBHEIF_CXX_FLAGS}
                    ${HEIF_CODEC_CMAKE_ARGS}
                    ${EP_TOOLCHAIN_ARGS}
                    ${EP_MSVC_RUNTIME_ARGS}
                    ${EP_APPLE_ARGS}
                DEPENDS ${HEIF_CODEC_DEPENDS}
                # Only the library itself — skip heifio/examples/etc.
                BUILD_COMMAND ${CMAKE_COMMAND} --build . --config $<CONFIG> --target heif
                INSTALL_COMMAND ${CMAKE_COMMAND} --install . --config $<CONFIG> --prefix ${LIBHEIF_INSTALL_DIR}/$<CONFIG>
                BUILD_ALWAYS OFF
                # See webp_build: Ninja needs the produced archive declared.
                BUILD_BYPRODUCTS
                    ${LIBHEIF_INSTALL_DIR}/$<CONFIG>/lib/${LIBHEIF_ARCHIVE_NAME}
            )
            set_property(TARGET heif_build PROPERTY FOLDER "third-party")

            # --- Stage 2: link the produced static library.
            # Install layout: <prefix>/<config>/include/libheif/*.h
            # (heif_version.h included) + <prefix>/<config>/lib/heif.lib. Each
            # config gets its own subdirectory so multi-config generators (VS)
            # never mix Debug/Release CRT variants. The artifact only exists
            # after heif_build runs — the path is recorded now and the
            # ordering is enforced via the heif -> heif_build dependency.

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
            if(TARGET aom_build)
                target_compile_definitions(heif INTERFACE HAS_AVIF_ENCODER)
            endif()

            # heif.lib is a static archive that only *references* the decoder
            # symbols — the codec archives themselves must be linked by the
            # final consumers (same pattern as sharpyuv for webp).
            set(HEIF_CODEC_IMPORTS "")

            if(TARGET de265_build)
                add_library(de265_static STATIC IMPORTED GLOBAL)
                foreach(_cfg Debug Release RelWithDebInfo MinSizeRel)
                    string(TOUPPER "${_cfg}" _cfgU)
                    set_target_properties(de265_static PROPERTIES
                        IMPORTED_LOCATION_${_cfgU} "${DE265_INSTALL_DIR}/${_cfg}/lib/${DE265_ARCHIVE_NAME}")
                endforeach()
                set_target_properties(de265_static PROPERTIES
                    IMPORTED_LOCATION "${DE265_INSTALL_DIR}/Release/lib/${DE265_ARCHIVE_NAME}")
                list(APPEND HEIF_CODEC_IMPORTS de265_static)
            endif()

            if(TARGET aom_build)
                add_library(aom_static STATIC IMPORTED GLOBAL)
                foreach(_cfg Debug Release RelWithDebInfo MinSizeRel)
                    string(TOUPPER "${_cfg}" _cfgU)
                    set_target_properties(aom_static PROPERTIES
                        IMPORTED_LOCATION_${_cfgU} "${AOM_INSTALL_DIR}/${_cfg}/lib/${AOM_ARCHIVE_NAME}")
                endforeach()
                set_target_properties(aom_static PROPERTIES
                    IMPORTED_LOCATION "${AOM_INSTALL_DIR}/Release/lib/${AOM_ARCHIVE_NAME}")
                list(APPEND HEIF_CODEC_IMPORTS aom_static)
            endif()

            if(HEIF_CODEC_IMPORTS)
                set_target_properties(heif_static PROPERTIES
                    INTERFACE_LINK_LIBRARIES "${HEIF_CODEC_IMPORTS}")
            endif()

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

# ---- TinyTIFF integration (bundled submodule, inline static build) ----
# TinyTIFF is only three C files plus headers, so compile it directly into a
# static library here (like LibRaw/giflib) instead of configuring it as an
# ExternalProject. Its own CMakeLists uses FILE_SET, which requires CMake
# >= 3.23, so the ExternalProject route failed on older Linux distros
# (e.g. Ubuntu 22.04 ships CMake 3.22) despite the project's 3.16 minimum.
# Inline compilation also removes the install tree/imported-target plumbing.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tinytiff/src/tinytiffreader.c")
    set(TINYTIFF_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/tinytiff/src)

    add_library(tinytiff STATIC
        ${TINYTIFF_SRC_DIR}/tinytiff_ctools_internal.c
        ${TINYTIFF_SRC_DIR}/tinytiffreader.c
        ${TINYTIFF_SRC_DIR}/tinytiffwriter.c)

    # The public headers include the generated tinytiff_version.h and
    # tinytiff_export.h, so both the source and binary dirs are on the
    # include path. TINYTIFF_STATIC_DEFINE keeps TINYTIFF_EXPORT empty.
    target_include_directories(tinytiff PUBLIC
        ${TINYTIFF_SRC_DIR}
        ${CMAKE_CURRENT_BINARY_DIR})
    target_compile_definitions(tinytiff PUBLIC TINYTIFF_STATIC_DEFINE)

    include(GenerateExportHeader)
    generate_export_header(tinytiff BASE_NAME tinytiff)

    # tinytiffreader.c embeds the version string from the generated header.
    # Use a function so the temporary PROJECT_VERSION does not leak.
    function(_imageio_configure_tinytiff_version out_file)
        set(PROJECT_VERSION "5.0.0.0")
        set(TINYTIFF_COMPILETIME "")
        set(TINYTIFF_GITVERSION "unknown")
        configure_file("${TINYTIFF_SRC_DIR}/tinytiff_version.h.in"
                       "${out_file}" @ONLY)
    endfunction()
    _imageio_configure_tinytiff_version("${CMAKE_CURRENT_BINARY_DIR}/tinytiff_version.h")

    # Probe the portable *_s helpers and 64-bit file offsets exactly like
    # upstream. On glibc ftello64/fseeko64 are only declared when
    # _LARGEFILE64_SOURCE is defined, so probe with it enabled and define it
    # on the target too; otherwise files are capped at 2 GB and the header
    # emits a #warning.
    include(CheckSymbolExists)
    check_symbol_exists(strcpy_s "string.h" TINYTIFF_HAVE_STRCPY_S)
    check_symbol_exists(fopen_s "stdio.h" TINYTIFF_HAVE_FOPEN_S)
    check_symbol_exists(fread_s "stdio.h" TINYTIFF_HAVE_FREAD_S)
    check_symbol_exists(sprintf_s "stdio.h" TINYTIFF_HAVE_SPRINTF_S)
    check_symbol_exists(strcat_s "string.h" TINYTIFF_HAVE_STRCAT_S)
    check_symbol_exists(memcpy_s "string.h" TINYTIFF_HAVE_MEMCPY_S)
    check_symbol_exists(memset_s "string.h" TINYTIFF_HAVE_MEMSET_S)
    check_symbol_exists(strnlen_s "string.h" TINYTIFF_HAVE_STRNLEN_S)
    check_symbol_exists(_ftelli64 "stdio.h" TINYTIFF_HAVE_FTELLI64)
    check_symbol_exists(_fseeki64 "stdio.h" TINYTIFF_HAVE_FSEEKI64)
    set(_tiny_saved_required_defs "${CMAKE_REQUIRED_DEFINITIONS}")
    if(NOT WIN32)
        set(CMAKE_REQUIRED_DEFINITIONS "-D_LARGEFILE64_SOURCE")
    endif()
    check_symbol_exists(ftello64 "stdio.h" TINYTIFF_HAVE_FTELLO64)
    check_symbol_exists(fseeko64 "stdio.h" TINYTIFF_HAVE_FSEEKO64)
    set(CMAKE_REQUIRED_DEFINITIONS "${_tiny_saved_required_defs}")

    foreach(_tiny_sym
            STRCPY_S FOPEN_S FREAD_S SPRINTF_S STRCAT_S MEMCPY_S MEMSET_S
            STRNLEN_S FTELLI64 FSEEKI64 FTELLO64 FSEEKO64)
        if(TINYTIFF_HAVE_${_tiny_sym})
            target_compile_definitions(tinytiff PRIVATE HAVE_${_tiny_sym})
        endif()
    endforeach()
    if(TINYTIFF_HAVE_FTELLO64 OR TINYTIFF_HAVE_FSEEKO64)
        target_compile_definitions(tinytiff PRIVATE _LARGEFILE64_SOURCE)
    endif()

    # Bundled third-party code is not held to the project's /WX bar.
    if(MSVC)
        target_compile_options(tinytiff PRIVATE /WX-)
    endif()

    message(STATUS "TIFF support: ENABLED (bundled TinyTIFF, static)")
else()
    message(STATUS "TIFF support: DISABLED — initialize ImageViewLib/io/tinytiff (git submodule update --init ImageViewLib/io/tinytiff)")
endif()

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
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/aom")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/aom/.*")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libde265")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/libde265/.*")
endif()
# stb is a header-only submodule, but its tree also ships stb_vorbis.c and
# test/tool sources that must not be compiled into ImageIO.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/stb")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/stb/.*")
endif()
# nanosvg is a header-only submodule; its example .c files define main()
# and must not be compiled into ImageIO.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/nanosvg")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/nanosvg/.*")
endif()

# TinyTIFF is compiled into its own static library above — exclude its whole
# tree from the globbed ImageIO sources.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tinytiff")
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/tinytiff/.*")
endif()

# fortify_shims.c provides the GNU fortify stubs for MinGW and the close()
# shim that giflib needs on MSVC, so keep it on every Windows toolchain
# (the _chk stubs and the close() shim are guarded per compiler inside).
if(NOT WIN32)
    list(FILTER SRC_FILE EXCLUDE REGEX ".*/fortify_shims\\.")
endif()

# Bundled third-party sources are not held to the project's warnings-as-errors
# bar (their own warnings are outside our control). TinyTIFF is compiled as a
# normal target now, so it opts out via /WX- in its own block above.
if(MSVC AND GIFLIB_SOURCES)
    set_source_files_properties(${GIFLIB_SOURCES} PROPERTIES COMPILE_OPTIONS "/WX-")
endif()

# ---- stb (header-only, github.com/OpenMediaSource/stb submodule) ----
# Provides stb_image.h / stb_image_write.h / stb_image_resize2.h. The
# implementations are compiled in imageio.cpp (image + image_write) and in
# ImGuiFileDialog.cpp (image_resize2). Declared as an INTERFACE target so the
# include dir can be shared with the app (plugin) without a second copy.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/stb/stb_image.h")
    add_library(stb INTERFACE)
    target_include_directories(stb INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/stb")
endif()

# ---- nanosvg (header-only, github.com/OpenMediaSource/nanosvg submodule) ----
# SVG parsing/rasterization (nanosvg.h + nanosvgrast.h). The implementations
# are compiled in imageio.cpp via NANOSVG_IMPLEMENTATION /
# NANOSVGRASTERIZER_IMPLEMENTATION.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/nanosvg/src/nanosvg.h")
    add_library(nanosvg INTERFACE)
    target_include_directories(nanosvg INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/nanosvg/src")
endif()

add_library(ImageIO OBJECT ${SRC_FILE} )

if(TARGET stb)
    target_link_libraries(ImageIO PRIVATE stb)
endif()

if(TARGET nanosvg)
    target_link_libraries(ImageIO PRIVATE nanosvg)
endif()

if(TARGET tinytiff)
    # The TinyTIFF source/generated-header dirs and TINYTIFF_STATIC_DEFINE
    # come in via the tinytiff target (usage requirements apply to OBJECT
    # libraries too).
    target_link_libraries(ImageIO PRIVATE tinytiff)
endif()

if(WITH_GIFLIB)
    target_include_directories(ImageIO PRIVATE ${GIFLIB_INCLUDE_DIRS})
endif()

if(TARGET webp)
    # HAS_LIBWEBP and the install include dir come in via the webp INTERFACE
    # target (usage requirements apply to OBJECT libraries too), and linking
    # enforces the webp_build -> ImageIO build order.
    target_link_libraries(ImageIO PRIVATE webp)
endif()

if(TARGET webpdemux)
    # imagewebp.cpp uses WebPDemuxGetChunk() to read the EXIF chunk.
    target_link_libraries(ImageIO PRIVATE webpdemux)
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
