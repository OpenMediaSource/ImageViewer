cmake_minimum_required(VERSION 3.16)
project(ImageViewTest)

set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../../ImageViewLib)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)

# GPU acceleration moved to imagegl-plugin; keep the GPU-only suites on disk but
# exclude them from the CPU-only ImageViewer test build.
list(FILTER SRC_FILE EXCLUDE REGEX "/(testAnime4K|testGlHdr2Sdr|testSdr2Hdr)\\.cpp$")

include_directories(${ImageViewLibDir}/image)
include_directories(${ImageViewLibDir}/utils)
include_directories(${ImageViewLibDir}/process)
include_directories(${ImageViewLibDir}/io)
include_directories(${ImageViewLibDir}/io/stb)
include_directories(${ImageViewLibDir}/common)
include_directories(${ImageViewLibDir})
link_directories(${ImageViewLibDir})

add_executable(ImageViewTest ${SRC_FILE})
target_include_directories(ImageViewTest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ImageViewApp/app)
target_sources(ImageViewTest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ImageViewApp/app/job_utils.cpp)
target_link_libraries(ImageViewTest gtest ImageView)
if(TARGET heif)
    target_link_libraries(ImageViewTest heif)
endif()

# The MinGW runtime DLLs (libstdc++-6, libgcc_s_sjlj-1, libwinpthread-1) live
# next to the compiler and are not on the default PATH of ctest-spawned
# processes — give every test process a PATH with the compiler bin dir
# prepended (baked from the configure-time PATH). Windows-only: POSIX finds
# its runtime through the normal loader, and CTest splits the ENVIRONMENT list
# on ';', so a ';'-joined PATH is invalid on macOS/Linux.
if(WIN32)
    get_filename_component(_mingw_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    file(TO_CMAKE_PATH "$ENV{PATH}" _configure_time_path)
    set(IMAGE_TEST_ENV_PATH "PATH=${_mingw_bin_dir};${_configure_time_path}")
    set(IMAGE_TEST_ENV_PREFIX "${IMAGE_TEST_ENV_PATH};")
else()
    set(IMAGE_TEST_ENV_PATH "")
    set(IMAGE_TEST_ENV_PREFIX "")
endif()

# YUV color matrix suites: the matrix is resolved once per process
# (imagecolormatrix.h), so each suite runs in its own CTest process with a
# dedicated environment variable. Tests skip themselves when the resolved
# matrix does not match, keeping the unfiltered run green.
add_test(NAME ImageViewTestYuvMatrixBt601 COMMAND ImageViewTest
    --gtest_filter=YuvMatrixBt601*)
set_tests_properties(ImageViewTestYuvMatrixBt601 PROPERTIES
    ENVIRONMENT "${IMAGE_TEST_ENV_PREFIX}IMAGE_YUV_COLOR_MATRIX=bt601")
add_test(NAME ImageViewTestYuvMatrixBt709 COMMAND ImageViewTest
    --gtest_filter=YuvMatrixBt709*)
set_tests_properties(ImageViewTestYuvMatrixBt709 PROPERTIES
    ENVIRONMENT "${IMAGE_TEST_ENV_PREFIX}IMAGE_YUV_COLOR_MATRIX=bt709")
add_test(NAME ImageViewTestYuvMatrixBt2020 COMMAND ImageViewTest
    --gtest_filter=YuvMatrixBt2020*)
set_tests_properties(ImageViewTestYuvMatrixBt2020 PROPERTIES
    ENVIRONMENT "${IMAGE_TEST_ENV_PREFIX}IMAGE_YUV_COLOR_MATRIX=bt2020")
add_test(NAME ImageViewTest COMMAND ImageViewTest)
set_tests_properties(ImageViewTest PROPERTIES
    ENVIRONMENT "${IMAGE_TEST_ENV_PATH}")

