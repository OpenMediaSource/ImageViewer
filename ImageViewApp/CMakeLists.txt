cmake_minimum_required(VERSION 3.16)

project(ImageViewApp VERSION 1.0.0 LANGUAGES CXX)
include(${PROJECT_SOURCE_DIR}/../config.cmake)
set(TARGET ImageViewApp)

#set(CMAKE_BUILD_TYPE "Debug")
#set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

FILE(GLOB SRC_FILE "app/*.cpp")

set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../ImageViewLib)
set(ImGuiLibDir ${CMAKE_CURRENT_SOURCE_DIR}/imgui)

include_directories(${ImGuiLibDir})
include_directories(${ImGuiLibDir}/misc)
include_directories(${ImGuiLibDir}/backend)
include_directories(${ImGuiLibDir}/plugins)

include_directories(${ImageViewLibDir}/image)
include_directories(${ImageViewLibDir}/utils)
include_directories(${ImageViewLibDir}/io)
include_directories(${ImageViewLibDir}/common)
include_directories(${ImageViewLibDir})
link_directories(${ImageViewLibDir})

add_subdirectory(${ImGuiLibDir})

add_executable(${TARGET} ${SRC_FILE})

# Platform-specific libraries
if(WIN32)
    target_link_libraries(${TARGET} ImageView opengl32 gdi32 dwmapi $<TARGET_OBJECTS:imgui>)
    set_target_properties(${TARGET} PROPERTIES WIN32_EXECUTABLE ON)
    # Statically link GCC runtime to avoid libgcc_s_sjlj-1.dll / libstdc++-6.dll dependency
    target_link_options(${TARGET} PRIVATE -static-libgcc -static-libstdc++)
elseif(UNIX)
    find_package(OpenGL REQUIRED)
    find_package(glfw3 REQUIRED)
    target_link_libraries(${TARGET} ImageView OpenGL::GL glfw $<TARGET_OBJECTS:imgui>)
endif()
