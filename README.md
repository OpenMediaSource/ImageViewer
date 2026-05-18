# ImageViewer
ImageViewer是一个包含ImageView相关转换库和GUI程序的项目。
# 项目说明
    ImageViewerLib是提供图片操作的一系列的实现库。  

## ImageViewer说明
    ImageViewerAPP是使用libImageView的基于OpenGL的一个图片查看器。  

## ImageViewLib说明
    实现各种Image格式的读取,转换工作和Image的方法封装

## ImageViewerUtils
    ImageViewerUtils使用libImageView的基于命令行的编写的一个图片处理器。  

## ImageViewerTest
    ImageViewerTest是基于谷歌测试框架gtest的一个单元测试项目,目前未使用.

## ThirdParty
    eigen:基础的数学运算库，主要包括线性代数的矩阵运算
    stb:基础的图片处理开源头文件

# 编译步骤
本项目使用cmake进行编译。
## Windows环境
SDK Version:sdk 10.22621.xxx
WDK Version:10.22621.xxx（可选）
## 编译
windows 平台cmake编译(默认使用MinGW编译器)：
```
mkdir -p build && cd  build
cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=<Debug|Release>
mingw32-make -j8
```
or
```
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=<Debug|Release>
cmake --build build --parallel 8
```
windows平台vs2022编译：
```
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --parallel 8 --config <Debug|Release>
```
## Linux环境
linux 平台cmake编译：
```
mkdir -p build && cd  build
cmake .. -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=<Debug|Release>
make -j8
```
or
```
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=<Debug|Release>
cmake --build build --parallel 8 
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
