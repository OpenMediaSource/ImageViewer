cmake_minimum_required(VERSION 3.0)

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
    add_compile_options(/MD)
else()
    message(STATUS "Other compiler")
endif()

set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../ImageViewLib)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/common COMMON_FILE)
set(FORMATTRANS_SRC_FILE ${COMMON_FILE})

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/formattrans FORMATTRANS_FILE)

list(APPEND FORMATTRANS_SRC_FILE ${FORMATTRANS_FILE})

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/common)

include_directories(${ImageViewLibDir}/image)
include_directories(${ImageViewLibDir}/utils)
include_directories(${ImageViewLibDir})
link_directories(${ImageViewLibDir})

add_executable(formattrans ${FORMATTRANS_SRC_FILE})
target_link_libraries(formattrans ImageView)