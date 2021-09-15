# ImageViewer

#### 介绍

主要功能就是一个图片查看器，可以查看日常常见的图片格式。包括jpg、png、bmp、yuv系列、rgb系列等格式的图片共50余种，
目前开发仅限于windows平台，后续准备开发linux平台。

#### 软件架构

 **项目架构说明**   
    ImageViewer是使用libImageView的基于QT5.9编写的一个图片查看器。  
    ImageViewerLib是提供图片操作的一系列的实现库。  
    ImageViewerUtils使用libImageView的基于命令行的编写的一个图片查看器。  
    ImageViewerTest是基于谷歌测试框架gtest的一个单元测试项目。  


 **ImageViewer说明**  
    主要是基于QT 5.9 开发的一款带有UI界面的图片查看器，数据流主要是UI界面 -> 控件响应 -> 图片加载类加载图片 -> UI控件显示图片。


#### 安装教程

windows 平台：直接运行exe即可，无需安装。

#### 使用说明

windows 平台

1.  运行imageviewer.exe
2.  对于常用PNG,JPEG,BMP图片可以忽略格式和尺寸参数，但是对于其他格式则需要设置准确的尺寸和格式参数。
3.  点击显示按钮进行显示
4.  其他功能添加ing

#### 参与贡献

诚邀各个开发者进行共同开发。


#### 特技

1.  使用 Readme\_XXX.md 来支持不同的语言，例如 Readme\_en.md, Readme\_zh.md
2.  Gitee 官方博客 [blog.gitee.com](https://blog.gitee.com)
3.  你可以 [https://gitee.com/explore](https://gitee.com/explore) 这个地址来了解 Gitee 上的优秀开源项目
4.  [GVP](https://gitee.com/gvp) 全称是 Gitee 最有价值开源项目，是综合评定出的优秀开源项目
5.  Gitee 官方提供的使用手册 [https://gitee.com/help](https://gitee.com/help)
6.  Gitee 封面人物是一档用来展示 Gitee 会员风采的栏目 [https://gitee.com/gitee-stars/](https://gitee.com/gitee-stars/)
