# 介绍
主要功能就是一个命令端图片查看器，可以查看日常常见的图片格式。包括jpg、png、bmp、yuv系列、rgb系列等格式的图片共50余种，
目前开发仅限于windows平台，后续准备开发linux平台。基本支持yuv系列，rgb系列，raw系列(即bayer格式系列)
支持的图像格式如下：
# 支持格式
依赖于ImageViewLib支持的格式
# 软件功能
终端运行ImageUtils.exe -h查看使用方法
e.g:
   将rgb24格式的图片转化为raw8_bggr格式的图片
   ImageViewUtils.exe -t 1 --is 640x480@RGB24 -i test_rgb24.rgb --os 640x480@BAYER8_BGGR -o test_bggr8.bayer