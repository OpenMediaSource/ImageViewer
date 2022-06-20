project(ImageViewTest)


aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/gtest/src SRC_FILE)


include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/gtest/include/gtest
    )

target_link_libraries(ImageViewTest ImageView)

add_executable(ImageViewTest ${SRC_FILE})
