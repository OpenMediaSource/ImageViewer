# ImageViewer
ImageViewer是一个包含ImageView相关转换库和GUI程序的项目。
# 项目说明
    ImageViewerLib是提供图片操作的一系列的实现库。  

## ImageViewer说明
    ImageViewerAPP是使用libImageView的基于QT5.15编的一个图片查看器。  

## ImageViewUtils说明
    基于terminal的的图片处理器。
## ImageViewerUtils
    ImageViewerUtils使用libImageView的基于命令行的编写的一个图片处理器。  
    ## ImageViewerTest
    ImageViewerTest是基于谷歌测试框架gtest的一个单元测试项目,目前未使用.
# 编译步骤
本项目可以基于qmake或者cmake进行编译。
需要在Windows平台安装QT5.15的开发库，或者需要需要将qt库的lib目录和bin目录加入PATH环境变量即可。
windows 平台cmake编译(默认使用MinGW编译器)：
```
mkdir -p build && cd  build
cmake .. -G "MinGW Makefiles"
mingw32-make -j8
```
or
```
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build --parallel 8 --config release
```
windows平台qmake编译：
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
cmake --build build --parallel 8 --config release
```
cmake 执行额外目标任务
```
cd build && make TestTask
cd build && make DeliveryTask
```
# 参与贡献

诚邀各个开发者进行共同开发。


# 特技

1.  使用 Readme\_XXX.md 来支持不同的语言，例如 Readme\_en.md, Readme\_zh.md
2.  Gitee 官方博客 [blog.gitee.com](https://blog.gitee.com)
3.  你可以 [https://gitee.com/explore](https://gitee.com/explore) 这个地址来了解 Gitee 上的优秀开源项目
4.  [GVP](https://gitee.com/gvp) 全称是 Gitee 最有价值开源项目，是综合评定出的优秀开源项目
5.  Gitee 官方提供的使用手册 [https://gitee.com/help](https://gitee.com/help)
6.  Gitee 封面人物是一档用来展示 Gitee 会员风采的栏目 [https://gitee.com/gitee-stars/](https://gitee.com/gitee-stars/)
