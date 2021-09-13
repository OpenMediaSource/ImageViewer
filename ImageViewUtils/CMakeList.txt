project(ImageViewer)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_FILE)


include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

target_link_libraries(ImageViewer ImageView)

add_executable(ImageViewer ${SRC_FILE})
