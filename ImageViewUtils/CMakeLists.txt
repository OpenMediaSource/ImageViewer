cmake_minimum_required(VERSION 3.16)

project(ImageViewUtils)

include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/config.cmake)

#set(CMAKE_BUILD_TYPE Debug)
#set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 17)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(STATUS "GCC compiler")
    add_compile_options(-Wall -Wextra -fPIC -fpermissive)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    message(STATUS "MSVC compiler")
    add_compile_options(/W4 /WX)
else()
    message(STATUS "Other compiler")
endif()

set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../ImageViewLib)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/common COMMON_FILE)
set(FORMATTRANS_SRC_FILE ${COMMON_FILE})

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/formattrans FORMATTRANS_FILE)
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/scale       SCALE_FILE)
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/rotate      ROTATE_FILE)
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/imgproc     IMGPROC_FILE)
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/licensetool LICENSETOOL_FILE)

list(APPEND FORMATTRANS_SRC_FILE ${FORMATTRANS_FILE})
set(SCALE_SRC_FILE  ${COMMON_FILE} ${SCALE_FILE})
set(ROTATE_SRC_FILE ${COMMON_FILE} ${ROTATE_FILE})
set(IMGPROC_SRC_FILE ${COMMON_FILE} ${IMGPROC_FILE})
set(LICENSETOOL_SRC_FILE ${LICENSETOOL_FILE})

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/common)

include_directories(${ImageViewLibDir}/image)
include_directories(${ImageViewLibDir}/utils)
include_directories(${ImageViewLibDir}/common)
include_directories(${ImageViewLibDir}/license)
include_directories(${ImageViewLibDir})
link_directories(${ImageViewLibDir})

add_executable(formattrans ${FORMATTRANS_SRC_FILE})
target_link_libraries(formattrans ImageView)

add_executable(scale ${SCALE_SRC_FILE})
target_link_libraries(scale ImageView)

add_executable(rotate ${ROTATE_SRC_FILE})
target_link_libraries(rotate ImageView)

add_executable(imgproc ${IMGPROC_SRC_FILE})
target_link_libraries(imgproc ImageView)

# Vendor-side activation-code signing tool. Built for internal use only and
# intentionally excluded from the portable package (see UTILS_EXES in
# ImageViewApp/CMakeLists.txt) so it is never shipped to end users.
add_executable(ImageViewLicenseTool ${LICENSETOOL_SRC_FILE})
target_link_libraries(ImageViewLicenseTool ImageView)

# Statically link MinGW runtime to avoid libgcc/libstdc++/winpthread DLL dependencies
if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    foreach(util_target formattrans scale rotate imgproc)
        target_link_options(${util_target} PRIVATE
            -static-libgcc
            -static-libstdc++
            -static
        )
    endforeach()
endif()