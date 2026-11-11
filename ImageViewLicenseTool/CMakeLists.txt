cmake_minimum_required(VERSION 3.16)

project(ImageViewLicenseTool LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../ImageViewLib)

include_directories(${ImageViewLibDir}/license)
include_directories(${ImageViewLibDir}/image)
include_directories(${ImageViewLibDir}/utils)
include_directories(${ImageViewLibDir}/process)
include_directories(${ImageViewLibDir}/common)
include_directories(${ImageViewLibDir})

add_executable(ImageViewLicenseTool main.cpp)
target_link_libraries(ImageViewLicenseTool ImageView)

if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(ImageViewLicenseTool PRIVATE
        -static-libgcc
        -static-libstdc++
        -static
    )
endif()
