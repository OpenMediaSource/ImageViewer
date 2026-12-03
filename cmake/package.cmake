if(NOT DEFINED APP_EXE)
    message(FATAL_ERROR "APP_EXE is required")
endif()

if(NOT DEFINED OUTPUT_ROOT)
    message(FATAL_ERROR "OUTPUT_ROOT is required")
endif()

if(NOT DEFINED PACKAGE_NAME)
    # Fallback for manual `cmake -P` invocations only. Note: in script mode
    # CMAKE_SYSTEM_PROCESSOR reflects the HOST; cross-builds get their
    # arch-specific name passed in by ImageViewApp's package target (which
    # sees the toolchain's CMAKE_SYSTEM_PROCESSOR).
    if(WIN32)
        set(PACKAGE_NAME "ImageViewer-win64-portable")
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|ARM64)$")
        set(PACKAGE_NAME "ImageViewer-linux-arm64-portable")
    else()
        set(PACKAGE_NAME "ImageViewer-linux-x64-portable")
    endif()
endif()

if(NOT DEFINED RESOURCE_DIR)
    message(STATUS "RESOURCE_DIR not set, skipping resource files")
endif()

if(NOT DEFINED PACKAGE_FORMAT)
    if(WIN32)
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

file(REMOVE_RECURSE "${PACKAGE_DIR}")
file(MAKE_DIRECTORY "${PACKAGE_DIR}")
file(COPY "${APP_EXE}" DESTINATION "${PACKAGE_DIR}")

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
)

set(PACKAGED_RUNTIME_FILES ${RESOLVED_RUNTIME_FILES})

foreach(RUNTIME_FILE ${RESOLVED_RUNTIME_FILES})
    file(COPY "${RUNTIME_FILE}" DESTINATION "${PACKAGE_DIR}")
endforeach()

if(UNRESOLVED_RUNTIME_FILES)
    message(WARNING "Unresolved runtime dependencies: ${UNRESOLVED_RUNTIME_FILES}")
endif()

# ---- Copy resource files (language files, etc.) ----
if(DEFINED RESOURCE_DIR AND EXISTS "${RESOURCE_DIR}")
    file(GLOB LANG_FILES "${RESOURCE_DIR}/*.lang")
    foreach(LANG_FILE ${LANG_FILES})
        file(COPY "${LANG_FILE}" DESTINATION "${PACKAGE_DIR}")
        get_filename_component(LANG_NAME "${LANG_FILE}" NAME)
        message(STATUS "Packaged resource: ${LANG_NAME}")
    endforeach()
endif()

# ---- Copy plugin directory (imagegl_plugin.dll + manifest) ----
if(DEFINED PLUGIN_DIR AND EXISTS "${PLUGIN_DIR}")
    file(COPY "${PLUGIN_DIR}/." DESTINATION "${PACKAGE_DIR}/plugins")
    message(STATUS "Packaged plugins from: ${PLUGIN_DIR}")
endif()

# ---- Copy additional utility executables ----
if(DEFINED UTILS_EXES)
    # Convert pipe-separated list to CMake list
    string(REPLACE "|" ";" UTILS_EXES "${UTILS_EXES}")
    foreach(UTIL_EXE ${UTILS_EXES})
        if(EXISTS "${UTIL_EXE}")
            file(COPY "${UTIL_EXE}" DESTINATION "${PACKAGE_DIR}")
            get_filename_component(UTIL_NAME "${UTIL_EXE}" NAME)
            message(STATUS "Packaged utility: ${UTIL_NAME}")

            # Resolve runtime dependencies for each utility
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
            )
            foreach(RUNTIME_FILE ${UTIL_RESOLVED})
                file(COPY "${RUNTIME_FILE}" DESTINATION "${PACKAGE_DIR}")
            endforeach()
            list(APPEND PACKAGED_RUNTIME_FILES ${UTIL_RESOLVED})
            if(UTIL_UNRESOLVED)
                message(STATUS "Unresolved dependencies for ${UTIL_NAME}: ${UTIL_UNRESOLVED}")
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
