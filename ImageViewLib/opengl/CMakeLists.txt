# OpenGL module for ImageViewLib
# Uses dynamic function pointer loading (glfuncs.h/cpp) — no GLAD/GLFW headers needed.

cmake_minimum_required(VERSION 3.10)
project(ImageGL)

# Collect all shader files for dependency tracking
file(GLOB_RECURSE SHADER_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.vert
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag
)

# Custom command to regenerate shaders_string.h from .frag/.vert sources
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/shaders_string.h
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/procshaders.py
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders_string.h
    DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/procshaders.py
        ${SHADER_SOURCES}
    COMMENT "Generating shaders_string.h from shader sources"
)

# Collect all source files
file(GLOB OPENGL_SRC CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/*.h
)

add_library(ImageGL STATIC ${OPENGL_SRC})
target_include_directories(ImageGL PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../image
)

# Link against system OpenGL library for symbol resolution
if(WIN32)
    target_link_libraries(ImageGL PUBLIC opengl32)
else()
    target_link_libraries(ImageGL PUBLIC ${CMAKE_DL_LIBS})
    find_library(LIBGL NAMES GL libGL.so.1 libGL.so)
    if(LIBGL)
        target_link_libraries(ImageGL PUBLIC ${LIBGL})
    endif()
    # X11 required by glheadless.cpp for headless GL context
    find_package(X11)
    if(X11_FOUND)
        target_include_directories(ImageGL PRIVATE ${X11_INCLUDE_DIR})
        target_link_libraries(ImageGL PRIVATE ${X11_LIBRARIES})
        target_compile_definitions(ImageGL PRIVATE HAS_X11)
    endif()
endif()
