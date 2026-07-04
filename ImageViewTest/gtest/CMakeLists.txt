cmake_minimum_required(VERSION 3.16)
project(gtest)


aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}
    )


add_library(gtest STATIC ${SRC_FILE})
target_link_libraries(gtest ImageView)
