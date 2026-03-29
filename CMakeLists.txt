cmake_minimum_required(VERSION 3.4.1)

project(ImageViewer)
#set(CMAKE_BUILD_TYPE "Debug")
set(CMAKE_BUILD_TYPE Release)

set(ImageViewLibDir ${PROJECT_SOURCE_DIR}/ImageViewLib)
set(ImageViewUtilsDir ${PROJECT_SOURCE_DIR}/ImageViewUtils)
set(ImageViewTestDir ${PROJECT_SOURCE_DIR}/ImageViewTest)
set(ImageViewAppDir ${PROJECT_SOURCE_DIR}/ImageViewApp)
set(ThirdPartyDir ${PROJECT_SOURCE_DIR}/ThirdParty)

#add_subdirectory(${ThirdPartyDir})
add_subdirectory(${ImageViewLibDir})
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  add_subdirectory(${ImageViewAppDir})
  add_subdirectory(${ImageViewUtilsDir})
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_subdirectory(${ImageViewUtilsDir})
else()
    message(STATUS "Other system")
endif()
# add_subdirectory(${ImageViewTestDir})

set(ImageViewRes ${PROJECT_SOURCE_DIR}/resource/testImage)
add_custom_target(TestTask
  COMMAND ImageViewUtils/ImageViewUtils -i ${ImageViewRes}/test_rgb24.rgb --is 640x480@RGB24 --os 640x480@NV12 -o test_nv12.yuv
  COMMAND ImageViewUtils/ImageViewUtils -i ${ImageViewRes}/test_nv12.yuv --is 640x480@NV12 --os 640x480@BGRA  -o test_bgra.rgb --pic test_bgra.bmp
  COMMAND ImageViewUtils/ImageViewUtils -i ${ImageViewRes}/test_bmp.bmp --is 800x500@BMP -o test_bgr24.rgb
  COMMAND ImageViewUtils/ImageViewUtils -i ${ImageViewRes}/test_nv12.yuv --is 640x480@NV12 --os 640x480@RGB24  -o test_rgb24.rgb --pic test_rgb24.ppm
  COMMAND ImageViewUtils/ImageViewUtils -i ${ImageViewRes}/test_ppm.ppm --is 640x480@PPM -o test_rgb24.rgb
  COMMAND ImageViewUtils/ImageViewUtils -i ${ImageViewRes}/test_nv12.yuv --is 640x480@NV12 --os 640x480@RGB24  -o test_rgb24.rgb --pic test_rgb24.jpg
  WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
)

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  add_custom_target(DeliveryTask
    COMMAND windeployqt --release ImageViewApp/ImageViewApp.exe
    WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
  )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_custom_target(ReleaseTask
    COMMAND linuxdeployqt ImageViewApp/ImageViewApp.exe -appimage
    WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
  )
else()
    message(STATUS "Other system")
endif()
# add_subdirectory(${ImageViewTestDir})
