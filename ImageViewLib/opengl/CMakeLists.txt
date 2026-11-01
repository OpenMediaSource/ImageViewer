# OpenGL module for ImageViewLib
# Uses glad2 for function loading and GLFW for headless context.

cmake_minimum_required(VERSION 3.16)
project(ImageGL)

set(GLAD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../ThirdParty/glad)
add_library(glad STATIC
    ${GLAD_DIR}/src/glad.c
)
target_include_directories(glad PUBLIC ${GLAD_DIR}/include)
if(MSVC)
    target_compile_options(glad PRIVATE /w)
endif()

# --- GLFW ---
set(GLFW_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../ThirdParty/glfw)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${GLFW_DIR} ${CMAKE_CURRENT_BINARY_DIR}/glfw EXCLUDE_FROM_ALL)

# --- Shader generation ---
file(GLOB_RECURSE SHADER_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.vert
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.glsl
)

# Resolve a usable Python interpreter: "python3" is not a valid command on
# Windows (where the interpreter is usually "python"), so prefer CMake's own
# discovery and fall back to "python3" for Unix.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    set(SHADER_PYTHON ${Python3_EXECUTABLE})
else()
    set(SHADER_PYTHON python3)
endif()

set(SHADER_STRING_HEADER ${CMAKE_CURRENT_SOURCE_DIR}/shaders_string.h)
set(SHADER_STRING_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/shaders_string.cpp)

add_custom_command(
    OUTPUT ${SHADER_STRING_HEADER} ${SHADER_STRING_SOURCE}
    COMMAND ${SHADER_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/procshaders.py
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders
        ${SHADER_STRING_HEADER}
        ${SHADER_STRING_SOURCE}
    DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/procshaders.py
        ${SHADER_SOURCES}
    COMMENT "Generating shader string table"
)

# --- ImageGL library ---
file(GLOB OPENGL_SRC CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/*.h
)
list(REMOVE_ITEM OPENGL_SRC ${SHADER_STRING_SOURCE})

add_library(ImageGL STATIC ${OPENGL_SRC} ${SHADER_STRING_SOURCE})
target_include_directories(ImageGL PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../image
    ${CMAKE_CURRENT_SOURCE_DIR}/../process
    ${CMAKE_CURRENT_SOURCE_DIR}/../utils
)
target_link_libraries(ImageGL PUBLIC glad glfw)

# Platform-specific: GLFW needs these on Linux
if(UNIX)
    target_link_libraries(ImageGL PUBLIC ${CMAKE_DL_LIBS})
endif()
