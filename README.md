# ImageViewer

#### 介绍

主要功能就是一个图片查看器，可以查看日常常见的图片格式。包括jpg、png、bmp、yuv系列、rgb系列等格式的图片共50余种，
目前开发仅限于windows平台，后续准备开发linux平台。基本支持yuv系列，rgb系列，raw系列(即bayer格式系列)
支持的图像格式如下：

**YUV系列图像格式**
| 图像格式(format) | 占用物理空间(bits)/像素(pix) | 有效物理空间(bits)/像素(pix)  | 使用平面（planes）|图像格式类型（format type）| 说明(description)|
|--|--|--|--|--|--|
| YUV | 24 |24  |1  |YUV444 |libva中不存在此格式，仅此提及而已|
| AYUV | 32 |32 |1 |YUV444 |packet格式，按照A、Y、U、V的顺序排布|
| 444P| 24 |24  |3 |YUV444 |三个平面分别保存Y、U、V数据|
| YV24| 24 |24  |3 |YUV444 |三平面分别保存Y,V,U数据|
| YV32| 32 |32  |4|YUV444  |四平面分别保存Y,V,U和A数据|
| Y410| 32 |32  |1|YUV444  |0x30313459|每个像素是四字节小端值，A,V,Y,U分别位于值的[31:30], [29:20], [19:10], [9:0]位上|
| Y416| 64 |64  |1 |YUV444 |0x36313459|每个像素采样顺序位A,V,Y,U,每个分量占用16位||
| YUY2| 16|16|1|YUV422 |none|
| VYUY| 16|16|1|YUV422 |none|
| YVYU| 16|16|1|YUV422  |none|
| P208| 16|16|2|YUV422  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| 422H| 16|16|3|YUV422  |三平面分别保存Y,U,V数据||
| Y210| 32|20|1|YUV422  |采样顺序为Y,U,Y,V,每个分量占用16位，但低6位被忽略|
| Y216| 32|32|1|YUV422  |采样顺序为Y,U,Y,V,每个分量占用16位|
| YV16| 16|16|1|YUV422  |三平面分别保存Y,V,U数据|
| NV16| 12|12|1|YUV422  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| NV61| 12|12|1|YUV422  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（V,U）数据对|
| P010| 32|20|1|YUV420  |每个采样数据为16位小端数据，低六位被忽略，两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| P016| 32|32|1|YUV420  |每个采样数据为16位小端数据，两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| NV12| 12|12|2|YUV420  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| NV21| 12|12|1|YUV420  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（V,U）数据对|
| YV12| 12|12|3|YUV420  |三平面分别保存Y,V,U数据|
| I420（IYUV）| 12|12|3|YUV420|三平面分别保存Y,U,V数据|
| I010| 24|15|3|YUV420  |每个采样数据为16位小端数据，低六位被忽略，三平面分别保存Y,V,U数据|
| 422V| 16|16|1|YUV440 |三平面分别保存Y,U,V数据|
| NV11| 12|12|1|YUV411  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| 411P| 12|12|1|YUV411  |三平面分别保存Y,U,V数据|
| 411R| 12|12|1|YUV411  |三平面分别保存Y,U,V数据，但是每个第四行为全亮度数据|

**RGB系列图像格式**
| 图像格式(gotmat) | 占用物理空间(bits)/像素(pix) | 有效物理空间(bits)/像素(pix)  | 使用平面（planes）| 说明(description)|
|--|--|--|--|--|
| RGBA| 32 |32  |1  | none|
| BGRA| 32 |32  |1  | none|
| ARGB| 32 |32  |1  | none|
| ABGR| 32 |32  |1  | none|
| RGBX| 32 |24  |1  | 像素的数据顺序位R,G,B,X,每个数据占用16位,X代表无效数据，但占用空间|
| BGRX| 32 |24  |1  | 像素的数据顺序位R,G,B,X,每个数据占用16位,X代表无效数据，但占用空间|
| XRGB| 32 |24  |1  |像素的数据顺序位X,R,G,B,每个数据占用16位,X代表无效数据，但占用空间|
| XBGR| 32 |24  |1  |像素的数据顺序位X,R,G,B,每个数据占用16位，X代表无效数据，但占用空间|
| RGBP| 24 |24  |3  | 三个平面分别包含R,G,B数据|
| BGRP| 24 |24  |3  |三个平面分别包含B,G,R数据|
| RGB565| 16 |16  |1 | R,G,B的数据分别位于[15:11], [10:5],[4:0]位上|
| BGR565| 16 |16  |1 | B,G,R的数据分别位于[15:11], [10:5],[4:0]位上|
| ARGB64| 64 |64  |1 | 像素的数据顺序位A,R,G,B每个数据占用16位|
| ABGR64| 64 |64  |1 |像素的数据顺序位A,B,G,R每个数据占用16位|
| AR30| 32 |32  |1  | 像素的数据顺序位A,R,G,B数据占用[31:30],[29:20], [19:10],[9:0]|
| AB30| 32 |32  |1  |像素的数据顺序位A,B,G,R数据占用[31:30],[29:20], [19:10],[9:0]|

**RAW系列图像格式**
| 图像格式(gotmat) | 占用物理空间(bits)/像素(pix) | 有效物理空间(bits)/像素(pix)  | 使用平面（planes）| 说明(description)|
|--|--|--|--|--|
| RAW8_RGGB| 8 |8  |1 | none|
| RAW8_GBGR| 8 |8  |1 | none|
| RAW8_BGGR| 8 |8  |1 | none|
| RAW8_GBRG| 8 |8  |1 | none|
| RAW10_RGGB| 16 |10  |1 | none|
| RAW10_GBGR| 16 |10  |1 | none|
| RAW10_BGGR| 16 |10  |1 | none|
| RAW10_GBRG| 16 |10  |1 | none|
| RAW12_RGGB| 16 |12  |1 | none|
| RAW12_GBGR| 16 |12  |1 | none|
| RAW12_BGGR| 16 |12  |1 | none|
| RAW12_GBRG| 16 |12  |1 | none|
| RAW16_RGGB| 16 |16  |1 | none|
| RAW16_GBGR| 16 |16  |1 | none|
| RAW16_BGGR| 16 |16  |1 | none|
| RAW16_GBRG| 16 |16  |1 | none|


#### 软件架构

 **项目架构说明**   
    ImageViewer是使用libImageView的基于QT5.15编的一个图片查看器。  
    ImageViewerLib是提供图片操作的一系列的实现库。  
    ImageViewerUtils使用libImageView的基于命令行的编写的一个图片处理器。  
    ImageViewerTest是基于谷歌测试框架gtest的一个单元测试项目,目前未使用.


 **ImageViewer说明**  
    主要是基于QT发的一款带有UI界面的图片查看器。

 **ImageViewUtils说明**  
    基于terminal的的图片处理器。

#### 编译教程
本项目可以基于qmake或者cmake进行编译。
需要在Windows平台安装QT5.15的开发库，或者需要需要将qt库的lib目录和bin目录加入PATH环境变量即可。
windows 平台cmake编译：
```
mkdir -p build && cd  build
cmake .. -G "MinGW Makefiles"
mingw32-make -j8
```
or
```
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build --parallel 8
```
windows 平台qmake编译：
```
mkdir qbuild
qmake  ImageView.pro -o qbuild
cd qbuild
mingw32-make -j8
```
需要在linux平台安装QT5.15的开发库，或者需要需要将qt库的lib目录和bin目录export到PATH环境变量即可。
linux 平台cmake编译：
```
mkdir -p build && cd  build
cmake .. -G "Unix Makefiles"
make -j8
```
or
```
cmake -S . -B build -G "Unix Makefiles"
cmake --build build --parallel 8
```
生成基于UI的ImageViewer工具和基于terminal的ImageUtils工具
#### 调试教程
windows或者Linux方法一致
```
cd 运行程序目录
gdb --args 运行程序
```
#### 安装教程

windows 平台：直接运行exe即可，无需安装。

#### ImageViewer使用说明

windows 平台

1.  运行ImageViewApp.exe
2.  对于常用PNG,JPEG,BMP,PBM,PGM，XBM,XGM等图片可以忽略格式和尺寸参数，但是对于其他格式则需要设置准确的尺寸和格式参数。
3.  点击显示按钮进行显示
4.  其他功能添加ing

linux 平台

和windows 平台使用方法一致

#### ImageUtils使用说明

windows 平台

终端运行ImageUtils.exe -h查看使用方法
e.g:
   将rgb24格式的图片转化为raw8_bggr格式的图片
   ImageViewUtils.exe -t 1 --is 640x480@RGB24 -i test_rgb24.rgb --os 640x480@RAW8_BGGR -o test_bggr8.bayer

linux 平台

和windows 平台使用方法一致

#### 参与贡献

诚邀各个开发者进行共同开发。


#### 特技

1.  使用 Readme\_XXX.md 来支持不同的语言，例如 Readme\_en.md, Readme\_zh.md
2.  Gitee 官方博客 [blog.gitee.com](https://blog.gitee.com)
3.  你可以 [https://gitee.com/explore](https://gitee.com/explore) 这个地址来了解 Gitee 上的优秀开源项目
4.  [GVP](https://gitee.com/gvp) 全称是 Gitee 最有价值开源项目，是综合评定出的优秀开源项目
5.  Gitee 官方提供的使用手册 [https://gitee.com/help](https://gitee.com/help)
6.  Gitee 封面人物是一档用来展示 Gitee 会员风采的栏目 [https://gitee.com/gitee-stars/](https://gitee.com/gitee-stars/)
