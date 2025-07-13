# 介绍

主要功能就是一个图片查看器,可以查看日常常见的图片格式。包括jpg、png、bmp、yuv系列、rgb系列等格式的图片共50余种,
目前开发仅限于windows平台,后续准备开发linux平台。基本支持yuv系列,rgb系列,raw系列(即bayer格式系列)
支持的图像格式如下:

# 软件功能
1. 支持各种YUV,RGB,Normal系列格式
YUV系列:YUV,AYUV,YUYV,NV12,NV21,NV16,NV61,P010,P016,I420等格式
RGB系列:RGBA,ARGB,BGRA,ABGR,XRGB,XBGR,RGB565,BGR565,RGB64,XRGB64,AR30,AB30等格式
Normal格式:常见的jpg,png,pgm格式等。对于Normal格式常用PNG,JPEG,BMP,PBM,PGM,XBM,XGM等图片可以忽略格式和尺寸参数,但是对于其他格式则需要设置准确的尺寸和格式参数。
具体参考软件界面格式下拉菜单。
2. 支持图像二进制数据查看和搜索功能
3. 查看图像缩放平移功能。
4. 支持图像相互转换功能。 
# 软件支持格式
依赖于ImageViewLib支持的格式
# ImageViewer使用说明
windows 平台
1.  直接运行ImageViewApp.exe
2.  设置格式和尺寸参数。
3.  图像即可进行查看

# 调试教程
windows或者Linux方法一致
```
cd 运行程序目录
gdb --args 运行程序
```
linux 平台
和windows 平台使用方法一致

