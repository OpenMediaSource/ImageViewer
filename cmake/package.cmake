if(NOT DEFINED APP_EXE)
    message(FATAL_ERROR "APP_EXE is required")
endif()

# APP_BUNDLE (macOS only): path to the .app directory. When set, the bundle is
# copied intact (it already carries Resources and the sandbox host) and the
# flat-file APP_EXE/RESOURCE_DIR copying is skipped.

if(NOT DEFINED OUTPUT_ROOT)
    message(FATAL_ERROR "OUTPUT_ROOT is required")
endif()

if(NOT DEFINED PACKAGE_NAME)
    # Fallback for manual `cmake -P` invocations only. Note: in script mode
    # CMAKE_SYSTEM_PROCESSOR reflects the HOST; cross-builds get their
    # arch-specific name passed in by ImageViewApp's package target (which
    # sees the toolchain's CMAKE_SYSTEM_PROCESSOR).
    # APP_VERSION keeps manual invocations on the same naming scheme as the
    # package target: ImageViewer-<version>-<arch>-portable.
    if(NOT DEFINED APP_VERSION)
        set(APP_VERSION "0.0.0")
        message(WARNING "APP_VERSION not set, assuming ${APP_VERSION}")
    endif()
    if(WIN32)
        set(PACKAGE_NAME "ImageViewer-${APP_VERSION}-win64-portable")
    elseif(APPLE)
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
            set(PACKAGE_NAME "ImageViewer-${APP_VERSION}-macos-arm64-portable")
        else()
            set(PACKAGE_NAME "ImageViewer-${APP_VERSION}-macos-x64-portable")
        endif()
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|ARM64)$")
        set(PACKAGE_NAME "ImageViewer-${APP_VERSION}-linux-arm64-portable")
    else()
        set(PACKAGE_NAME "ImageViewer-${APP_VERSION}-linux-x64-portable")
    endif()
endif()

if(NOT DEFINED RESOURCE_DIR AND NOT DEFINED APP_BUNDLE)
    message(STATUS "RESOURCE_DIR not set, skipping resource files")
endif()

# Runtime dependency harvesting is for Linux/Windows builds whose third-party
# libraries are shared objects. macOS links static archives plus system
# frameworks, and cross builds (osxcross on Linux) cannot inspect Mach-O imports
# with the host objdump, so Darwin package targets pass RESOLVE_RUNTIME_DEPS=OFF.
if(NOT DEFINED RESOLVE_RUNTIME_DEPS)
    set(RESOLVE_RUNTIME_DEPS ON)
endif()

# Signing command. Native macOS uses Apple's codesign; a Linux cross build
# cannot, so it injects rcodesign (apple-codesign) and the matching argument
# list, e.g. -DCODESIGN_EXECUTABLE=rcodesign -DCODESIGN_ARGS=sign.
if(NOT DEFINED CODESIGN_ARGS)
    set(CODESIGN_ARGS --force --deep --sign -)
endif()

if(NOT DEFINED PACKAGE_FORMAT)
    if(WIN32 OR APPLE)
        set(PACKAGE_FORMAT "zip")
    else()
        set(PACKAGE_FORMAT "gnutar")
    endif()
endif()

if(PACKAGE_FORMAT STREQUAL "zip")
    set(PACKAGE_FILE "${OUTPUT_ROOT}/${PACKAGE_NAME}.zip")
    set(PACKAGE_CREATE_FLAGS "cf")
elseif(PACKAGE_FORMAT STREQUAL "gnutar")
    set(PACKAGE_FILE "${OUTPUT_ROOT}/${PACKAGE_NAME}.tar.gz")
    set(PACKAGE_CREATE_FLAGS "czf")
else()
    message(FATAL_ERROR "Unsupported PACKAGE_FORMAT: ${PACKAGE_FORMAT}")
endif()

set(PACKAGE_DIR "${OUTPUT_ROOT}/ImageViewer")
if(DEFINED APP_BUNDLE)
    get_filename_component(PACKAGE_BUNDLE_NAME "${APP_BUNDLE}" NAME)
endif()

file(REMOVE_RECURSE "${PACKAGE_DIR}")
file(MAKE_DIRECTORY "${PACKAGE_DIR}")

if(DEFINED APP_BUNDLE)
    # macOS: ship the .app bundle intact. Its Contents/Resources already holds
    # the .lang files and Contents/MacOS the sandbox host (staged by the build),
    # so no flat-file copying or dylib harvesting is needed — the app links only
    # static archives plus system frameworks.
    if(NOT EXISTS "${APP_BUNDLE}")
        message(FATAL_ERROR "APP_BUNDLE does not exist: ${APP_BUNDLE}")
    endif()
    file(COPY "${APP_BUNDLE}" DESTINATION "${PACKAGE_DIR}")
    set(PACKAGED_APP_BUNDLE
        "${PACKAGE_DIR}/${PACKAGE_BUNDLE_NAME}")
else()
    file(COPY "${APP_EXE}" DESTINATION "${PACKAGE_DIR}")

    set(PACKAGED_RUNTIME_FILES "")
    if(RESOLVE_RUNTIME_DEPS)
        file(GET_RUNTIME_DEPENDENCIES
            EXECUTABLES "${APP_EXE}"
            RESOLVED_DEPENDENCIES_VAR RESOLVED_RUNTIME_FILES
            UNRESOLVED_DEPENDENCIES_VAR UNRESOLVED_RUNTIME_FILES
            POST_EXCLUDE_REGEXES
                ".*[Ww]indows[/\\\\].*"
                ".*[Ss]ystem32[/\\\\].*"
                "api-ms-.*"
                "ext-ms-.*"
                "^/lib/.*"
                "^/lib64/.*"
                "^/usr/lib/.*"
                "^/usr/lib64/.*"
                "^/System/Library/.*"
        )

        set(PACKAGED_RUNTIME_FILES ${RESOLVED_RUNTIME_FILES})

        foreach(RUNTIME_FILE ${RESOLVED_RUNTIME_FILES})
            file(COPY "${RUNTIME_FILE}" DESTINATION "${PACKAGE_DIR}")
        endforeach()

        if(UNRESOLVED_RUNTIME_FILES)
            message(WARNING "Unresolved runtime dependencies: ${UNRESOLVED_RUNTIME_FILES}")
        endif()
    endif()
endif()

# ---- Copy resource files (language files, etc.) ----
# Bundled builds carry them in Contents/Resources already.
if(NOT DEFINED APP_BUNDLE AND DEFINED RESOURCE_DIR AND EXISTS "${RESOURCE_DIR}")
    file(GLOB LANG_FILES "${RESOURCE_DIR}/*.lang")
    foreach(LANG_FILE ${LANG_FILES})
        file(COPY "${LANG_FILE}" DESTINATION "${PACKAGE_DIR}")
        get_filename_component(LANG_NAME "${LANG_FILE}" NAME)
        message(STATUS "Packaged resource: ${LANG_NAME}")
    endforeach()
endif()

# ---- Plugins are NOT part of this package ----
# The imagegl plugin (DLL + signed license + manifest) is released by the
# imagegl-plugin repo itself; this package ships only the app, the CLI tools and
# the sandbox host. A stale plugins/ tree or *.lic left in a reused build dir
# must not leak into dist, so scrub and then verify.
if(DEFINED PLUGIN_DIR)
    message(STATUS "PLUGIN_DIR ignored - plugins are released by the plugin repo")
endif()
file(REMOVE_RECURSE "${PACKAGE_DIR}/plugins")
file(GLOB STRAY_LICENSE_FILES
    "${PACKAGE_DIR}/*.lic"
    "${PACKAGE_DIR}/*/*.lic"
    "${PACKAGE_DIR}/*/*/*.lic")
if(DEFINED PACKAGED_APP_BUNDLE)
    # A locally staged plugin lands in Contents/MacOS/plugins/imagegl.
    file(REMOVE_RECURSE "${PACKAGED_APP_BUNDLE}/Contents/MacOS/plugins")
    file(GLOB_RECURSE BUNDLED_LICENSE_FILES
        "${PACKAGED_APP_BUNDLE}/Contents/MacOS/*.lic")
    list(APPEND STRAY_LICENSE_FILES ${BUNDLED_LICENSE_FILES})
endif()
if(STRAY_LICENSE_FILES)
    file(REMOVE ${STRAY_LICENSE_FILES})
endif()

# ---- Copy additional utility executables ----
set(PACKAGED_UTIL_FILES "")
if(DEFINED UTILS_EXES)
    # Convert pipe-separated list to CMake list
    string(REPLACE "|" ";" UTILS_EXES "${UTILS_EXES}")
    foreach(UTIL_EXE ${UTILS_EXES})
        if(EXISTS "${UTIL_EXE}")
            file(COPY "${UTIL_EXE}" DESTINATION "${PACKAGE_DIR}")
            get_filename_component(UTIL_NAME "${UTIL_EXE}" NAME)
            list(APPEND PACKAGED_UTIL_FILES "${PACKAGE_DIR}/${UTIL_NAME}")
            message(STATUS "Packaged utility: ${UTIL_NAME}")

            # Resolve runtime dependencies for each utility
            if(RESOLVE_RUNTIME_DEPS)
                file(GET_RUNTIME_DEPENDENCIES
                    EXECUTABLES "${UTIL_EXE}"
                    RESOLVED_DEPENDENCIES_VAR UTIL_RESOLVED
                    UNRESOLVED_DEPENDENCIES_VAR UTIL_UNRESOLVED
                    POST_EXCLUDE_REGEXES
                        ".*[Ww]indows[/\\\\].*"
                        ".*[Ss]ystem32[/\\\\].*"
                        "api-ms-.*"
                        "ext-ms-.*"
                        "^/lib/.*"
                        "^/lib64/.*"
                        "^/usr/lib/.*"
                        "^/usr/lib64/.*"
                        "^/System/Library/.*"
                )
                foreach(RUNTIME_FILE ${UTIL_RESOLVED})
                    file(COPY "${RUNTIME_FILE}" DESTINATION "${PACKAGE_DIR}")
                endforeach()
                list(APPEND PACKAGED_RUNTIME_FILES ${UTIL_RESOLVED})
                if(UTIL_UNRESOLVED)
                    message(STATUS "Unresolved dependencies for ${UTIL_NAME}: ${UTIL_UNRESOLVED}")
                endif()
            endif()
        else()
            message(WARNING "Utility executable not found: ${UTIL_EXE}")
        endif()
    endforeach()
endif()

# Windows targets use the static MSVC CRT (/MT, /MTd). Fail
# loudly if a stale /MD build leaks a redistributable runtime DLL into the
# portable package, instead of shipping a package that fails on clean hosts.
if(WIN32)
    set(MSVC_RUNTIME_DLLS "")
    foreach(RUNTIME_FILE ${PACKAGED_RUNTIME_FILES})
        get_filename_component(RUNTIME_NAME "${RUNTIME_FILE}" NAME)
        string(TOLOWER "${RUNTIME_NAME}" RUNTIME_NAME_LOWER)
        if(RUNTIME_NAME_LOWER MATCHES "^(msvcp|vcruntime|ucrtbase|concrt|vccorlib).*[.]dll$")
            list(APPEND MSVC_RUNTIME_DLLS "${RUNTIME_NAME}")
        endif()
    endforeach()
    if(MSVC_RUNTIME_DLLS)
        list(REMOVE_DUPLICATES MSVC_RUNTIME_DLLS)
        message(FATAL_ERROR
            "Portable package depends on MSVC runtime DLLs: ${MSVC_RUNTIME_DLLS}. "
            "Rebuild with the static CRT (/MT for Release, /MTd for Debug) "
            "and remove stale build directories configured with /MD.")
    endif()
endif()

# Release gate: imagegl_plugin.dll, its license and the plugin manifests belong
# to the plugin repo's own release. ImageViewer's portable package must never
# carry them, so fail loudly instead of shipping a mixed bundle.
if(EXISTS "${PACKAGE_DIR}/plugins")
    message(FATAL_ERROR
        "Portable package contains a plugins/ directory: ${PACKAGE_DIR}/plugins. "
        "Plugins are released by the plugin repo and must not be bundled here.")
endif()
file(GLOB PACKAGED_LICENSE_FILES
    "${PACKAGE_DIR}/*.lic"
    "${PACKAGE_DIR}/*/*.lic"
    "${PACKAGE_DIR}/*/*/*.lic")
if(PACKAGED_LICENSE_FILES)
    message(FATAL_ERROR
        "Portable package contains plugin license files: ${PACKAGED_LICENSE_FILES}. "
        "Licenses ship with the plugin release, not with ImageViewer.")
endif()
if(DEFINED PACKAGED_APP_BUNDLE)
    if(EXISTS "${PACKAGED_APP_BUNDLE}/Contents/MacOS/plugins")
        message(FATAL_ERROR
            "macOS package contains a plugins/ directory: "
            "${PACKAGED_APP_BUNDLE}/Contents/MacOS/plugins. "
            "Plugins are released by the plugin repo and must not be bundled here.")
    endif()
    file(GLOB_RECURSE BUNDLED_LICENSE_FILES
        "${PACKAGED_APP_BUNDLE}/Contents/MacOS/*.lic")
    if(BUNDLED_LICENSE_FILES)
        message(FATAL_ERROR
            "macOS package contains plugin license files: ${BUNDLED_LICENSE_FILES}. "
            "Licenses ship with the plugin release, not with ImageViewer.")
    endif()
endif()

# ---- macOS: ad-hoc code signature ----
# No Developer ID is available, so notarization is impossible; an ad-hoc
# signature still keeps Gatekeeper at the standard "unidentified developer"
# prompt instead of a hard failure. Sign after all files are in place, and sign
# the CLI tools too so each Mach-O is individually valid.
#
# CODESIGN_EXECUTABLE/CODESIGN_ARGS are injectable so a Linux cross build can
# use rcodesign (apple-codesign) instead of Apple's codesign:
#   -DCODESIGN_EXECUTABLE=rcodesign -DCODESIGN_ARGS=sign
if(DEFINED PACKAGED_APP_BUNDLE)
    if(NOT CODESIGN_EXECUTABLE)
        find_program(CODESIGN_EXECUTABLE codesign)
    endif()
    if(NOT CODESIGN_EXECUTABLE)
        message(FATAL_ERROR
            "codesign not found; install the Xcode command line tools or pass "
            "-DCODESIGN_EXECUTABLE=rcodesign -DCODESIGN_ARGS=sign")
    endif()
    foreach(SIGN_PATH ${PACKAGED_APP_BUNDLE} ${PACKAGED_UTIL_FILES})
        execute_process(
            COMMAND "${CODESIGN_EXECUTABLE}" ${CODESIGN_ARGS} "${SIGN_PATH}"
            RESULT_VARIABLE CODESIGN_RESULT
            OUTPUT_QUIET
            ERROR_VARIABLE CODESIGN_ERROR)
        if(NOT CODESIGN_RESULT EQUAL 0)
            message(FATAL_ERROR
                "codesign failed for ${SIGN_PATH}: ${CODESIGN_ERROR}")
        endif()
        message(STATUS "Ad-hoc signed: ${SIGN_PATH}")
    endforeach()
endif()

file(REMOVE "${PACKAGE_FILE}")
execute_process(
    COMMAND ${CMAKE_COMMAND} -E tar ${PACKAGE_CREATE_FLAGS} "${PACKAGE_FILE}" --format=${PACKAGE_FORMAT} ImageViewer
    WORKING_DIRECTORY "${OUTPUT_ROOT}"
    RESULT_VARIABLE PACKAGE_RESULT
)

if(NOT PACKAGE_RESULT EQUAL 0)
    message(FATAL_ERROR "Failed to create portable package: ${PACKAGE_FILE}")
endif()

message(STATUS "Portable package created: ${PACKAGE_FILE}")
