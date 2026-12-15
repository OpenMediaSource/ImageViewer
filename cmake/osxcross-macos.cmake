# Cross-compile for macOS on a non-Apple host with osxcross.
#
# Usage (from the repository root):
#   cmake -S . -B build-docker-macos-arm64 -G Ninja \
#     -DCMAKE_BUILD_TYPE=Release \
#     -DCMAKE_TOOLCHAIN_FILE=cmake/osxcross-macos.cmake
#
# Inputs (environment variables are the source of truth so ExternalProject
# children, which are configured by the build tool at build time, see the same
# toolchain):
#   OSXCROSS_ROOT  osxcross installation root (default: /opt/osxcross)
#   OSXCROSS_ARCH  arm64 or x86_64 (default: host architecture)
#
# The osxcross installation is queried with `osxcross-conf`, so no SDK version
# is hard-coded here. Only single-architecture builds are supported (the project
# rejects universal binaries); build arm64 and x86_64 in separate trees.

set(CMAKE_SYSTEM_NAME Darwin)

set(OSXCROSS_ROOT "$ENV{OSXCROSS_ROOT}" CACHE PATH "osxcross installation root")
if(NOT OSXCROSS_ROOT)
    set(OSXCROSS_ROOT "/opt/osxcross")
endif()

set(OSXCROSS_CONF "${OSXCROSS_ROOT}/target/bin/osxcross-conf")
if(NOT EXISTS "${OSXCROSS_CONF}")
    message(FATAL_ERROR
        "osxcross not found at ${OSXCROSS_ROOT} (missing ${OSXCROSS_CONF}). "
        "Build the docker/Dockerfile.macos image or point OSXCROSS_ROOT at an "
        "existing osxcross installation.")
endif()

execute_process(
    COMMAND "${OSXCROSS_CONF}"
    OUTPUT_VARIABLE _osxcross_conf
    ERROR_VARIABLE _osxcross_conf_error
    RESULT_VARIABLE _osxcross_conf_result)
if(NOT _osxcross_conf_result EQUAL 0)
    message(FATAL_ERROR "osxcross-conf failed: ${_osxcross_conf_error}")
endif()

# osxcross-conf prints shell `export OSXCROSS_<NAME>="value"` lines.
foreach(_name TARGET TARGET_DIR SDK SUPPORTED_ARCHS)
    string(REGEX MATCH "OSXCROSS_${_name}=\"([^\"]*)\""
        _osxcross_match "${_osxcross_conf}")
    if(NOT _osxcross_match)
        message(FATAL_ERROR
            "osxcross-conf did not report OSXCROSS_${_name}:\n${_osxcross_conf}")
    endif()
    set(_osxcross_${_name} "${CMAKE_MATCH_1}")
endforeach()

set(OSXCROSS_ARCH "$ENV{OSXCROSS_ARCH}" CACHE STRING "macOS target architecture")
if(NOT OSXCROSS_ARCH AND CMAKE_SYSTEM_PROCESSOR)
    # Nested ExternalProject configures receive the parent's
    # -DCMAKE_SYSTEM_PROCESSOR, so it is a reliable fallback.
    set(OSXCROSS_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
endif()
if(OSXCROSS_ARCH MATCHES "^(aarch64|arm64)$")
    set(OSXCROSS_ARCH "arm64")
else()
    set(OSXCROSS_ARCH "x86_64")
endif()

# Fail early if the SDK was installed with another architecture set, otherwise
# the compiler wrapper does not exist and configure dies with a cryptic error.
if(NOT "${_osxcross_SUPPORTED_ARCHS}" MATCHES "(^| )${OSXCROSS_ARCH}( |$)")
    message(FATAL_ERROR
        "osxcross was built without ${OSXCROSS_ARCH}; supported: "
        "${_osxcross_SUPPORTED_ARCHS}")
endif()

set(OSXCROSS_HOST "${OSXCROSS_ARCH}-apple-${_osxcross_TARGET}")
set(_osxcross_bin "${_osxcross_TARGET_DIR}/bin")
if(NOT EXISTS "${_osxcross_bin}/${OSXCROSS_HOST}-clang")
    message(FATAL_ERROR
        "osxcross compiler wrapper not found: "
        "${_osxcross_bin}/${OSXCROSS_HOST}-clang")
endif()

set(CMAKE_SYSTEM_PROCESSOR "${OSXCROSS_ARCH}")
set(CMAKE_C_COMPILER "${_osxcross_bin}/${OSXCROSS_HOST}-clang")
set(CMAKE_CXX_COMPILER "${_osxcross_bin}/${OSXCROSS_HOST}-clang++")

# The project only supports single-architecture builds; every child build
# inherits the same value through ExternalProject arguments.
set(CMAKE_OSX_ARCHITECTURES "${OSXCROSS_ARCH}" CACHE STRING
    "macOS target architecture" FORCE)
set(CMAKE_OSX_SYSROOT "${_osxcross_SDK}" CACHE PATH "macOS SDK" FORCE)

set(CMAKE_AR "${_osxcross_bin}/${OSXCROSS_HOST}-ar" CACHE FILEPATH "ar" FORCE)
set(CMAKE_RANLIB "${_osxcross_bin}/${OSXCROSS_HOST}-ranlib" CACHE FILEPATH
    "ranlib" FORCE)
set(CMAKE_NM "${_osxcross_bin}/${OSXCROSS_HOST}-nm" CACHE FILEPATH "nm" FORCE)
set(CMAKE_STRIP "${_osxcross_bin}/${OSXCROSS_HOST}-strip" CACHE FILEPATH
    "strip" FORCE)
set(CMAKE_INSTALL_NAME_TOOL "${_osxcross_bin}/${OSXCROSS_HOST}-install_name_tool"
    CACHE FILEPATH "install_name_tool" FORCE)

set(CMAKE_FIND_ROOT_PATH "${_osxcross_SDK}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
