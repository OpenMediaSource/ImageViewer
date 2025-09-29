cmake_minimum_required(VERSION 3.0)

project(ImageViewUtils)

include(${PROJECT_SOURCE_DIR}/../config.cmake)

#set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_CXX_STANDARD 11)

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  #add_compile_options(/MT)
  add_compile_options(/MD)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -fpermissive" )
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fPIC -fpermissive")
else()
  message(STATUS "Other system")
endif()

set(TARGET ${PROJECT_NAME})
set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../ImageViewLib)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)

include_directories(${ImageViewLibDir}/src)
link_directories(${ImageViewLibDir}/lib)

add_executable(${TARGET} ${SRC_FILE})

target_link_libraries(${TARGET} ImageView )