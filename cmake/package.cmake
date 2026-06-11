if(NOT DEFINED APP_EXE)
    message(FATAL_ERROR "APP_EXE is required")
endif()

if(NOT DEFINED OUTPUT_ROOT)
    message(FATAL_ERROR "OUTPUT_ROOT is required")
endif()

if(NOT DEFINED PACKAGE_NAME)
    if(WIN32)
        set(PACKAGE_NAME "ImageViewer-win64-portable")
    else()
        set(PACKAGE_NAME "ImageViewer-linux-x64-portable")
    endif()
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

foreach(RUNTIME_FILE ${RESOLVED_RUNTIME_FILES})
    file(COPY "${RUNTIME_FILE}" DESTINATION "${PACKAGE_DIR}")
endforeach()

if(UNRESOLVED_RUNTIME_FILES)
    message(WARNING "Unresolved runtime dependencies: ${UNRESOLVED_RUNTIME_FILES}")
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
