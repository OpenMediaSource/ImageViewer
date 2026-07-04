cmake_minimum_required(VERSION 3.16)

project(ImageViewTest)

set(GoogleTestLibDir ${CMAKE_CURRENT_SOURCE_DIR}/gtest)
set(UnitsTestLibDir ${CMAKE_CURRENT_SOURCE_DIR}/UnitTest)

add_subdirectory(${GoogleTestLibDir})
add_subdirectory(${UnitsTestLibDir})
