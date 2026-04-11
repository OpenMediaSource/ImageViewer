cmake_minimum_required(VERSION 3.16)

project(ImageViewApp VERSION 1.0.0 LANGUAGES CXX)
include(${PROJECT_SOURCE_DIR}/../config.cmake)
set(TARGET ImageViewApp)

#set(CMAKE_BUILD_TYPE "Debug")
set(CMAKE_BUILD_TYPE Release)
set(CMAKE_VERBOSE_MAKEFILE 1)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)



#开启MOC、RCC和UIC，则会在预处理之前先进行MOC、RCC和UIC操作
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
 
#设置UIC的查找路径，UIC默认会在引用ui头文件的源代码路径下查找ui文件，而我们的ui文件存放在其它文件夹下
set(CMAKE_AUTOUIC_SEARCH_PATHS ${CMAKE_CURRENT_SOURCE_DIR}/res)
 
#设置可执行文件的输出路径，默认在哪个路径编译则会放在哪个路径，而我们是在/build下编译，要存放在/bin路径
#set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
find_package(Qt5 REQUIRED COMPONENTS Core Gui Widgets)
#将各个文件夹下的所有文件打包
FILE(GLOB ${PROJECT_NAME}_SOURCES "./src/*.cpp")
FILE(GLOB ${PROJECT_NAME}_UI "./res/*.ui")
FILE(GLOB ${PROJECT_NAME}_QRC "./qrc/*.qrc")

# set(SRC_DIR   ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(QT5_INCLUDE_DIRS ${Qt5Core_INCLUDE_DIRS} ${Qt5Gui_INCLUDE_DIRS} ${Qt5Widgets_INCLUDE_DIRS})
set(ImageViewLibDir ${CMAKE_CURRENT_SOURCE_DIR}/../ImageViewLib)

#将/include路径包含到查找头文件路径
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)
include_directories(${PROJECT_SOURCE_DIR})
# include_directories(${QT6_INCLUDE_DIRS})
include_directories(${ImageViewLibDir}/src)
link_directories(${ImageViewLibDir}/lib)
# message("${Qt5_DIR}")
# message("${Qt5_FOUND}")
# message("${Qt5_INCLUDE_DIRS}")
# message("${Qt5Core_INCLUDE_DIRS}")
# message("${Qt5Widgets_INCLUDE_DIRS}")

# qt_add_executable(${TARGET}
#     ${${PROJECT_NAME}_UI}
#     ${${PROJECT_NAME}_SOURCES}
#     ${${PROJECT_NAME}_QRC}
#     )
#直接将上述的所有文件进行编译和内部链接，ui和qrc以及包含Qt扩展语法的文件由于开启了开启MOC、RCC和UIC，因此会被自行处理
add_executable(${TARGET}
          ${${PROJECT_NAME}_UI}
          ${${PROJECT_NAME}_SOURCES}
          ${${PROJECT_NAME}_QRC}
          )       
          
#FILE(GLOB SRC_FILE "app/*.cpp")
#add_executable(${TARGET} ${SRC_FILE} $<TARGET_OBJECTS:imgui>)       
#和Qt的库进行链接
target_link_libraries(${TARGET} Qt5::Core Qt5::Gui Qt5::Widgets ImageView)

set_target_properties(${TARGET} PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)


