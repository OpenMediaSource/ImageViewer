# ImageViewer

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++ Standard](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![Build System](https://img.shields.io/badge/build-CMake-green.svg)](https://cmake.org/)

ImageViewer 是一个跨平台的图像查看与处理工具集，包含 GUI 图像查看器、图像处理核心库、命令行工具集和单元测试框架。

---

## 目录

- [项目架构](#项目架构)
- [界面预览](#界面预览)
- [功能特性](#功能特性)
- [支持的图像格式](#支持的图像格式)
- [目录结构](#目录结构)
- [第三方依赖](#第三方依赖)
- [编译指南](#编译指南)
- [绿色包打包](#绿色包打包)
- [使用说明](#使用说明)
- [参与贡献](#参与贡献)
- [许可证](#许可证)

---

## 项目架构

```
┌─────────────────────────────────────────────────────┐
│                  ImageViewer                         │
├───────────────┬──────────────┬──────────────────────┤
│ ImageViewApp  │ ImageViewLib │  ImageViewUtils      │
│ (GUI 查看器)   │ (核心库)      │  (命令行工具)          │
├───────────────┴──────────────┴──────────────────────┤
│                ImageViewTest (单元测试)               │
└─────────────────────────────────────────────────────┘
```

### ImageViewApp — GUI 图像查看器

基于 **Dear ImGui** + **OpenGL**（GLAD + GLFW）的跨平台桌面图像查看器，提供：

- 图像文件打开与预览（支持缩放、平移）
- **拖放打开**（从资源管理器拖放图片/文件夹到窗口直接打开）
- **最近文件列表**（File 菜单显示最近 10 个文件，跨会话持久化）
- **多窗口级联**（打开多个图像时窗口自动偏移，避免重叠）
- **窗口最大化**（F11 / Ctrl+F 切换无边栏全屏模式）
- 多种图像格式探测与读取
- **异步图像加载**（后台线程 I/O + 主线程纹理上传，大图不卡 UI）
- **GIF 动画支持**（多帧读取、帧延迟信息）
- **多页 TIFF 支持**（读取全部页面）
- 实时格式转换与导出
- 像素级内存编辑器（Hex 视图）
- 色域转换（sRGB ↔ XYZ）
- 可调节的字体大小与 UI 主题
- **多语言支持**（中文/英文，启动时自动检测系统语言，支持运行时切换）
- 图像探针（Shift+点击查看像素值）
- **跨平台支持**（Windows / Linux，x64 与 ARM64）


### ImageViewLib — 图像处理核心库

静态库，封装了完整的图像 I/O 与处理能力：

| 模块 | 路径 | 功能 |
|------|------|------|
| **图像 I/O** | `io/` | PNG / JPEG / BMP / GIF / TIFF / PPM / PGM / PBM / XBM / XPM / WebP / HEIF(可选) / AVIF(可选) / RAW(可选) 等格式的读写 |
| **图像核心** | `image/` | Mat 类（类 OpenCV API）、格式定义、**统一错误码体系** |
| **格式转换** | `process/` | RGB ↔ YUV ↔ RAW ↔ GRAY 全格式互转 |
| **图像处理** | `process/` | 缩放、旋转、去噪、色彩空间转换 |
| **OpenGL GPU 加速** | `opengl/` | GLAD2 函数加载 + GLFW 上下文、着色器驱动格式转换（GLFormatConverter）、GPU 图像特效（GLImageProcess）、无头渲染（glheadless） |
| **工具函数** | `utils/` | 日志系统、文件工具、trace 调试 |

### ImageViewUtils — 命令行工具

基于 ImageViewLib 的命令行图像处理工具集：

| 工具 | 功能 | GPU 加速 |
|------|------|----------|
| `formattrans` | 图像格式转换 | `--hw` 选项 |
| `scale` | 图像缩放 | `--hw` 选项 |
| `rotate` | 图像旋转 | `--hw` 选项 |

所有工具支持 `--size/-s` + `--if` 参数风格，可配合自动化流水线使用。

### ImageViewTest — 单元测试

基于 Google Test 框架的单元测试项目，覆盖格式转换等核心功能。

---

## 界面预览

### ImageViewer — 主界面

![ImageViewer 主界面](resource/res/ImageViewer.JPG)

### YUV Viewer — YUV 图像查看

![YUV Viewer](resource/res/YUVViewer.JPG)

---

## 支持的图像格式

### 标准图像格式（可读写）

| 格式 | 扩展名 | 读 | 写 | 说明 |
|------|--------|----|-----|------|
| PNG | `.png` | ✅ | ✅ | |
| JPEG | `.jpg` `.jpeg` | ✅ | ✅ | |
| BMP | `.bmp` | ✅ | ✅ | |
| GIF | `.gif` | ✅ (多帧) | ✅ | |
| TIFF | `.tiff` `.tif` | ✅ (多页) | ✅ | |
| PPM | `.ppm` | ✅ | ✅ | |
| PGM | `.pgm` | ✅ | ✅ | |
| PBM | `.pbm` | ✅ | ✅ | |
| XBM | `.xbm` | ✅ | ✅ | |
| XPM | `.xpm` | ✅ | ✅ | |
| WebP | `.webp` | ✅ | ✅ | 需 libwebp |
| HEIF | `.heif` `.heic` | ✅ | ✅ | 需 libheif（可选） |
| AVIF | `.avif` | ✅ | ✅ | 需 libheif（可选） |
| QOI | `.qoi` | ✅ | — | 原生解码 |
| ICO / CUR | `.ico` `.cur` | ✅ | — | 原生；PNG 条目 + DIB（1/4/8/24/32bpp） |
| ICNS | `.icns` | ✅ | — | 原生；仅 PNG 条目 |
| DDS | `.dds` | ✅ 子集 | — | 未压缩 RGB(A)/L8 + DXT1/3/5 |
| KTX | `.ktx` | ✅ 子集 | — | KTX 1.1 未压缩（RGB/RGBA/BGRA/L/LA） |
| Camera RAW | `.cr2` `.nef` `.arw` `.dng` 等 | ✅ | — | 需 LibRaw（可选） |

> JPEG 2000（`.jp2` `.j2k` `.jph` `.jpx`）可被探测，但当前不支持解码；DDS 的 DX10 / BC6H / BC7、KTX 压缩纹理与 KTX2 亦未支持。

格式的读/写能力由 `NsFormat::isFormatReadable()` / `isFormatWritable()` 查询（可选库缺失时对应格式能力为 0）。GUI 中转换/批处理的**输出下拉仅列出可写格式**，输入与格式选择器**仅列出可读格式**，格式名后附带 `(RW)`（读写）/`(R)`（只读）/`(W)`（只写）标记。可用 `queryReadableFormats()` / `queryWritableFormats()` 获取对应格式列表。

### RGB 格式系列

`RGBA` `BGRA` `ARGB` `ABGR` `RGBX` `BGRX` `XRGB` `XBGR` `RGB24` `BGR24` `RGBP` `BGRP` `RGB565` `BGR565` `ARGB64` `ABGR64` `AR30` `AB30` `ARGB4` `XRGB4` `A1RGB5` `X1RGB5`

### YUV 格式系列

| 系列 | 格式 |
|------|------|
| **YUV 4:4:4** | `YUV` `AYUV` `444P` `YV24` `YV32` `Y410` `Y416` |
| **YUV 4:2:2** | `YUY2` `VYUY` `YVYU` `P208` `422H` `Y210` `Y216` `YV16` `NV16` `NV61` `P010` `P016` |
| **YUV 4:2:0** | `NV12` `NV21` `YV12` `I420` `I010` |
| **YUV 4:4:0** | `422V` |
| **YUV 4:1:1** | `NV11` `411P` `411R` |

### BAYER 格式系列

`BAYER8` / `BAYER10` / `BAYER12` / `BAYER16` 各支持 4 种 Bayer 排列：

`RGGB` `GRBG` `BGGR` `GBRG`

### 灰度格式

`Y8` `Y16` `Y800`

---

## 目录结构

```
ImageViewer/
├── CMakeLists.txt                  # 顶层 CMake 配置
├── cmake/                          # CMake 辅助脚本
│   ├── config.cmake                # 构建时间配置脚本
│   └── package.cmake               # 绿色包打包脚本
├── LICENSE                         # MIT 许可证
├── README.md
│
├── ImageViewApp/                   # GUI 应用程序
│   ├── CMakeLists.txt
│   ├── config.h.in                 # 构建配置模板
│   ├── app/
│   │   ├── app.h                   # 应用上下文与状态定义
│   │   ├── app.cpp                 # UI 渲染逻辑 (Dear ImGui)
│   │   ├── i18n.h                  # 多语言支持接口
│   │   ├── i18n.cpp                # 多语言支持实现
│   │   └── main.cpp                # Win32 + OpenGL 入口
│   ├── res/
│   │   └── i18n_zh_CN.lang         # 中文翻译文件
│   ├── imgui/                      # Dear ImGui 子模块 (核心库)
│   │   ├── imgui.cpp / imgui.h
│   │   ├── backends/               # Win32 / OpenGL3 后端
│   │   └── misc/                   # 杂项 (stdlib, freetype 等)
│   └── plugins/                    # 独立插件 (已从 imgui 子模块中提取)
│       ├── ImGuiFD/                # 文件拖放回调
│       ├── imGuiFileDialog/        # 文件对话框
│       ├── zoomableImage/          # 可缩放图像控件
│       ├── memoryEditor/           # 内存十六进制编辑器
│       ├── imgInspect/             # 像素探针
│       ├── textEditor/             # 文本编辑器
│       └── imGuiNotify/            # Toast 通知
│
├── ImageViewLib/                   # 图像处理核心库
│   ├── CMakeLists.txt
│   ├── common/
│   │   └── imagedefines.h          # 平台宏、统一错误码、通用定义
│   ├── image/                      # 图像核心
│   │   ├── image.h / image.cpp     # Mat 类 (类 OpenCV API)
│   │   ├── imageformat.h / .cpp    # 格式枚举与元数据
│   │   ├── imagecal.h / .cpp       # FFT 等数学运算
│   │   ├── imagepixel.h / .cpp     # 像素级操作
│   │   ├── imagergb.cpp            # RGB 格式转换
│   │   ├── imageyuv.cpp            # YUV 格式转换
│   │   └── imagebayer.cpp           # BAYER 转换
│   ├── io/                         # 图像文件读写
│   │   ├── imageio.h / .cpp        # I/O 调度器（统一 readFrame 接口）
│   │   ├── imageinfo.h             # 格式探测
│   │   ├── imagegif.h / .cpp       # GIF 编解码（多帧、基于 giflib）
│   │   ├── imageppm.h / .cpp       # PPM/PGM/PBM 编解码
│   │   ├── imagetiff.h / .cpp      # TIFF 编解码（多页支持）
│   │   ├── imagexpm.h              # XBM/XPM 编解码
│   │   ├── imagewebp.h / .cpp      # WebP 编解码 (libwebp)
│   │   ├── imageheif.h / .cpp      # HEIF/AVIF 编解码 (libheif, 可选)
│   │   ├── imageraw.h / .cpp       # Camera RAW 解码 (LibRaw, 可选)
│   │   ├── imageqoi.h / .cpp       # QOI 解码（原生）
│   │   ├── imageico.h / .cpp       # ICO/CUR 解码（原生）
│   │   ├── imageicns.h / .cpp      # ICNS 解码（原生）
│   │   ├── imagedds.h / .cpp       # DDS 解码（未压缩 + DXT1/3/5）
│   │   ├── imagektx.h / .cpp       # KTX 解码（KTX1 未压缩子集）
│   │   ├── tinyjpg.h / .cpp        # Tiny JPEG 编码器
│   │   ├── fortify_shims.c          # MinGW fortify 桩 / MSVC close() 兼容
│   │   ├── tinytiff/               # TinyTIFF 子模块
│   │   ├── giflib/                 # giflib 子模块
│   │   ├── libwebp/                # libwebp 子模块
│   │   ├── libheif/                # libheif 子模块 (可选)
│   │   └── libraw/                 # LibRaw 子模块 (可选)
│   ├── process/                    # 图像处理
│   │   ├── imagefmttrans.h / .cpp  # 格式转换调度
│   │   ├── imagecstrans.h / .cpp   # 色彩空间转换 (sRGB ↔ XYZ)
│   │   ├── imagescale.h / .cpp     # 图像缩放
│   │   ├── imagerotate.h / .cpp    # 图像旋转
│   │   ├── imagedenoise.h / .cpp   # 图像去噪
│   │   ├── imageprocess.h          # 图像处理接口 (Scale/Rotate/Denoise)
│   │   └── imagecommon.h   # 图像处理公共函数
│   ├── opengl/                     # OpenGL GPU 加速
│   │   ├── shaders/                # GLSL 着色器源文件
│   │   ├── shaders_string.h        # 内嵌 GLSL 源码（自动生成）
│   │   ├── procshaders.py          # 着色器代码生成脚本
│   │   ├── glformattrans.h / .cpp     # GPU 格式转换器
│   │   ├── glheadless.h / .cpp     # 无头 OpenGL 上下文
│   │   ├── imagepro.h / .cpp       # GPU 图像特效（CRT/模糊/卡通等 20+ 种）
│   │   ├── shaderloader.h / .cpp   # 着色器加载器
│   │   └── gl_debug.h              # OpenGL 调试日志
│   ├── utils/                      # 工具函数
│   │   ├── imageutils.h / .cpp     # 文件与字符串工具
│   │   ├── log.h / .cpp            # 日志系统
│   │   └── imagetrace.h / .cpp     # 调试 trace
│   └── Eigen/                      # Eigen 线性代数库
│
├── ImageViewUtils/                 # 命令行工具
│   ├── CMakeLists.txt
│   ├── common/
│   │   ├── cmdline.h               # 命令行解析库
│   │   ├── xgetopt.h / xgetopt.c   # GNU getopt 兼容实现
│   │   ├── inireader.h / .cpp      # INI 配置读取
│   │   └── config.ini              # 示例配置文件
│   ├── formattrans/
│   │   └── formatrans.cpp          # 格式转换主程序
│   ├── scale/
│   │   └── scale.cpp               # 图像缩放工具
│   └── rotate/
│       └── rotate.cpp              # 图像旋转工具
│
├── ImageViewTest/                  # 单元测试
│   ├── CMakeLists.txt
│   ├── gtest/                      # Google Test 框架
│   └── unittest/
│       └── src/
│           ├── main.cpp
│           ├── testTransferFunc.cpp
│           ├── testImageCore.cpp   # Mat 所有权 / PPM / TIFF / ImRead 回归
│           ├── testImageFormats.cpp # QOI/ICO/ICNS/DDS/KTX 解码
│           ├── test.h
│           ├── testdata.h
│           └── testdef.h
│
├── ThirdParty/                     # 第三方子模块
│   ├── glad/                       # glad2 OpenGL 函数加载器
│   └── glfw/                       # GLFW 窗口/上下文管理
│
└── resource/                       # 测试资源
    ├── testImage/                  # 测试用图片
    ├── outImage/                   # 输出目录
    └── res/                        # 应用资源
```

---

## 第三方依赖

| 库 | 版本 | 用途 | 许可 |
|----|------|------|------|
| [Dear ImGui](https://github.com/ocornut/imgui) | latest | GUI 框架 | MIT |
| [GLAD2](https://github.com/Dav1dde/glad) | 2.x | OpenGL 函数加载 | MIT / Apache 2.0 |
| [GLFW](https://github.com/glfw/glfw) | 3.x | 窗口与 OpenGL 上下文管理 | Zlib |
| [Eigen](https://eigen.tuxfamily.org/) | 3.x | 线性代数 / 矩阵运算 | MPL 2.0 |
| [stb](https://gitee.com/OpenMedia/stb) | v2.30 (子模块) | 图像编解码 (PNG/JPEG/BMP/HDR) | MIT / Public Domain |
| [TinyTIFF](https://github.com/jkriege2/TinyTIFF) | 3.x | TIFF 读写 | LGPL |
| [libwebp](https://github.com/webmproject/libwebp) | latest | WebP 编解码 | BSD-3 |
| [libheif](https://github.com/strukturag/libheif) | 1.x | HEIF/AVIF 编解码 (可选) | LGPL |
| [LibRaw](https://github.com/LibRaw/LibRaw) | latest | Camera RAW 解码 (可选) | LGPL / CDDL |
| [Tiny JPEG Encoder](https://github.com/serge-rgb/TinyJPEG) | latest | JPEG 编码 | Public Domain |
| [Google Test](https://github.com/google/googletest) | 1.x | 单元测试框架 | BSD-3 |
| [imageinfo](https://github.com/xiaozhuai/imageinfo) | latest | 图像格式探测 | MIT |

---

## 编译指南

### 前置要求

- **CMake** ≥ 3.16
- **C++17** 编译器
  - Windows: MSVC 2022,MinGW-Posix版本(GCC ≥ 8)或 MinGW-w64 (GCC ≥ 8)
  - Linux: GCC ≥ 8 或 Clang ≥ 10
- **OpenGL** 开发库 (Linux 需安装 `libgl1-mesa-dev`)

### 子模块同步(可选)

```bash
cd ImageViewer
git submodule update --init --recursive
```

### Windows

#### MinGW-w64

```bash
mkdir -p build && cd build
cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
mingw32-make -j8
```

或使用单行命令：

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 8
```

#### Visual Studio 2022

```bash
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --parallel 8 --config Release
```

##### Windows on ARM64

使用 VS 2022 的 ARM64 平台生成（与 x64 构建目录相互独立，避免缓存冲突）：

```bash
cmake -S . -B build-arm64 -G "Visual Studio 17 2022" -A ARM64
cmake --build build-arm64 --parallel 8 --config Release
```

> 说明：libwebp 在 ARM64 上自动使用 NEON 路径（SSE/AVX 源码被排除）；便携包名为
> `ImageViewer-win-arm64-portable`。运行验证需在 ARM64 设备（或 Windows on ARM 模拟器）上进行。

### Linux

#### 预安装
```bash
apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev
```

```bash
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 8
```

#### Linux aarch64（x64 主机交叉编译）

在 x64 主机(Ubuntu 22.04 示例)上交叉编译 Linux aarch64 版本。产物命名自动带 `linux-arm64`。

1. 安装交叉工具链与 arm64 版依赖（需先启用 multiarch，否则 `:arm64` 包无法安装）：

```bash
sudo dpkg --add-architecture arm64
# 在 /etc/apt/sources.list 为 amd64 源加 [arch=amd64,i386]，并新增 arm64 源：
#   deb [arch=arm64] http://ports.ubuntu.com/ubuntu-ports jammy main universe
sudo apt update
sudo apt install gcc-aarch64-linux-gnu g++-aarch64-linux-gnu \
  libx11-dev:arm64 libxrandr-dev:arm64 libxinerama-dev:arm64 \
  libxcursor-dev:arm64 libxi-dev:arm64 libgl1-mesa-dev:arm64
```

2. 构建（与 x64 构建目录相互独立，避免缓存冲突）：

```bash
cmake -S . -B build-arm64 -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake
cmake --build build-arm64 --parallel 8
```

### 可选功能

| 功能 | CMake 选项 | 依赖 | 说明 |
|------|------------|------|------|
| GIF 支持 | `-DWITH_GIFLIB=OFF` 可关闭 | [giflib](https://gitee.com/OpenMedia/giflib) (已作为 submodule 集成) | GIF87a/89a 多帧读写，RGBA 输出支持透明色 |
| WebP 支持 | 自动检测 | [libwebp](https://github.com/webmproject/libwebp) | WebP 编解码（stb_image 已提供解码回退） |
| HEIF/AVIF 支持 | `-DWITH_LIBHEIF=ON` | [libheif](https://gitee.com/OpenMedia/libheif) (已作为 submodule 集成) | 需 GCC ≥ 10 / C++20 |
| Camera RAW 支持 | 自动检测 | [LibRaw](https://github.com/LibRaw/LibRaw) (已作为 submodule 集成) | 支持 .cr2 .nef .arw .dng 等格式 |

```bash
# 启用 HEIF/AVIF 支持
cmake -S . -B build -G "MinGW Makefiles" -DWITH_LIBHEIF=ON
cmake --build build --parallel 8
```

### 构建产物

| 目标 | 输出 |
|------|------|
| `ImageViewApp` | `ImageViewApp.exe` (Windows GUI) |
| `ImageView` | `libImageView.a` (静态库) |
| `formattrans` | `formattrans(.exe)` (格式转换工具) |
| `scale` | `scale(.exe)` (图像缩放工具) |
| `rotate` | `rotate(.exe)` (图像旋转工具) |
| `ImageViewTest` | 单元测试可执行文件 |

### 单元测试

测试用例的资源路径相对于 `ImageViewTest/UnitTest/src`，请从该目录运行：

```bash
cmake --build build --config Release --target ImageViewTest
cd ImageViewTest/UnitTest/src
../../../build/ImageViewTest/UnitTest/Release/ImageViewTest.exe   # Windows (MSVC)
```

> MinGW 生成的可执行文件位于 `build/ImageViewTest/UnitTest/`（无 `Release/` 子目录）。

---

## 绿色包打包

项目提供 `package_ImageViewApp_portable` 目标，用于生成只包含 `ImageViewApp` 和必要运行时依赖的绿色包。

### Windows

```bash
cmake -S . -B build_rel -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DWITH_LIBWEBP=ON -DWITH_LIBHEIF=OFF
cmake --build build_rel --target package_ImageViewApp_portable
```

输出文件：

```text
build_rel/dist/ImageViewer-win64-portable.zip
```

### Linux

```bash
cmake -S . -B build_rel -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DWITH_LIBWEBP=ON -DWITH_LIBHEIF=OFF -DWITH_LIBRAW=ON
cmake --build build_rel --target package_ImageViewApp_portable
```

aarch64 交叉编译打包（工具链文件见 [Linux aarch64](#linux-aarch64x64-主机交叉编译)）：

```bash
cmake -S . -B build_rel-arm64 -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
      -DWITH_LIBWEBP=ON -DWITH_LIBHEIF=OFF -DWITH_LIBRAW=ON \
      -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake
cmake --build build_rel-arm64 --target package_ImageViewApp_portable
```

输出文件（按目标架构自动命名）：

```text
build_rel/dist/ImageViewer-linux-x64-portable.tar.gz
build_rel-arm64/dist/ImageViewer-linux-arm64-portable.tar.gz
```

---

## 使用说明

### ImageViewApp (GUI)

启动后通过菜单操作：

- **拖放文件/文件夹**: 从资源管理器拖放图片或文件夹到窗口直接打开
- **File → Open** (`Ctrl+O`): 打开图像文件，自动探测格式
- **File → Recent Files**: 最近打开的 10 个文件（灰显已删除的文件，Tooltip 显示完整路径）
- **File → Clear Recent Files**: 清空最近文件列表
- **F11 / Ctrl+F**: 切换图像窗口最大化（无边栏全屏）
- **图像窗口选项卡**:
  - **View**: 图像显示区域（缩放/平移/Shift+Click 像素探针）
  - **Info**: 图像信息（分辨率、格式、文件大小）
  - **Hex**: 像素级十六进制编辑器
  - **Convert**: 格式转换与导出
- **Settings → FontSize**: 调整 UI 字体大小
- **Settings → Language**: 切换界面语言（中文/英文），启动时自动检测系统语言

### formattrans — 格式转换

```bash
# 基本格式转换
formattrans -i input.rgb -s 1920x1080 --if RGB24 --of NV12 -o output.yuv

# GPU 加速转换
formattrans -i input.rgb -s 1920x1080 --if RGB24 --of NV12 -o output.yuv --hw

# 转换并生成预览图
formattrans -i input.yuv -s 640x480 --if NV12 --of BGRA -o output.rgb --pic preview.bmp
```

### scale — 图像缩放

```bash
# CPU 缩放
scale -i input.rgb -s 1920x1080 --if RGB24 --os 640x480 -o output.rgb

# GPU 加速缩放
scale -i input.rgb -s 1920x1080 --if RGB24 --os 640x480 -o output.rgb --hw
```

### rotate — 图像旋转

```bash
# CPU 旋转 (90/180/270 度或任意角度)
rotate -i input.rgb -s 1920x1080 --if RGB24 --angle 90 -o output.rgb

# GPU 加速旋转
rotate -i input.rgb -s 1920x1080 --if RGB24 --angle 90 -o output.rgb --hw
```

### 通用参数说明

| 参数 | 适用工具 | 说明 |
|------|---------|------|
| `-i <file>` | 全部 | 输入文件路径 |
| `-o <file>` | 全部 | 输出文件路径 |
| `-s WxH` | 全部 | 输入图像尺寸，格式为 `<宽度>x<高度>` |
| `--if <FORMAT>` | 全部 | 输入图像格式（如 NV12, RGB24, RGBA） |
| `--of <FORMAT>` | formattrans | 输出图像格式 |
| `--os WxH` | scale | 输出图像尺寸 |
| `--angle <度>` | rotate | 旋转角度（0/90/180/270 或任意角度） |
| `--pic <file>` | formattrans | 将输出同时保存为图片预览（支持 bmp/jpg/ppm） |
| `--hw` | 全部 | 启用 OpenGL GPU 硬件加速 |
| `--cfg <file>` | 全部 | 从 INI 配置文件读取参数 |

---

## 参与贡献

欢迎任何形式的贡献！包括但不限于：

- 🐛 报告 Bug 或提交 Feature Request
- 📝 改进文档和注释
- 🔧 修复 Bug 或实现新功能
- 🧪 编写单元测试
- 🎨 改进 UI/UX 设计

### 贡献流程

1. Fork 本仓库
2. 创建特性分支 (`git checkout -b feature/amazing-feature`)
3. 提交更改 (`git commit -m 'feat: add amazing feature'`)
4. 推送到分支 (`git push origin feature/amazing-feature`)
5. 创建 Pull Request

### 代码风格

- C++17 标准
- 命名空间: `NsImage` (图像核心) / `NsFormat` (格式) / `NsUtils` (工具)
- 遵循周边代码的命名与注释风格

---

## 隐私策略

本软件是完全离线的本地应用程序，不收集任何个人信息，不进行网络通信。详见 [隐私策略](doc/privacy-policy.md)。

---

## 许可证

本项目基于 [MIT License](LICENSE) 开源。

第三方库分别遵循其各自的许可证，详见各库的 `LICENSE` 文件。
