cmake_minimum_required(VERSION 3.16)

project(ImageViewTest)

set(GoogleTestLibDir ${CMAKE_CURRENT_SOURCE_DIR}/gtest)
set(UnitsTestLibDir ${CMAKE_CURRENT_SOURCE_DIR}/UnitTest)

# Google Test is vendored as a submodule of the upstream distribution. Only the
# gtest library is needed; skip googlemock and the install rules.
set(BUILD_GMOCK OFF CACHE BOOL "Build googlemock (unused by ImageViewTest)")
set(INSTALL_GTEST OFF CACHE BOOL "Disable googletest install rules")

add_subdirectory(${GoogleTestLibDir})
add_subdirectory(${UnitsTestLibDir})
