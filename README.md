# ImageViewer

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++ Standard](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![Build System](https://img.shields.io/badge/build-CMake-green.svg)](https://cmake.org/)

ImageViewer 是一个跨平台的图像查看与处理工具集，包含 GUI 图像查看器、图像处理核心库、命令行工具集和单元测试框架。

---

## 目录

- [项目架构](#项目架构)
- [界面预览](#界面预览)
- [文档导航](#文档导航)
- [图像格式支持](#图像格式支持)
- [目录结构](#目录结构)
- [第三方依赖](#第三方依赖)
- [编译指南](#编译指南)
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

基于 **Dear ImGui** + **OpenGL**（GLAD + GLFW）的跨平台桌面图像查看器，提供查看、对比、批量格式转换、批量缩放、超分（Anime4K 4K）五种模式，支持多窗口、异步加载、缩放/平移、像素探针、十六进制查看和中英文界面。

完整菜单、操作流程、快捷键和常见问题见 [ImageViewer 用户使用说明书](doc/imageviewer-app-manual.md)。

### ImageViewLib — 图像处理核心库

静态库，封装图像 I/O、`Mat` 容器、格式体系、格式转换、缩放/旋转/降噪、GPU 加速、日志与性能统计。

公开 API、头文件清单、错误码和调用示例见 [ImageViewLib 公开 API 使用说明](doc/imageviewlib-api.md)；各格式的位宽与平面布局见 [ImageViewLib 格式说明](ImageViewLib/README.md)。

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

## 文档导航

| 文档 | 内容 |
|------|------|
| [编译指南](doc/build-guide.md) | 构建系统概览、各平台编译、可选功能、单元测试与绿色包打包 |
| [ImageViewer 用户使用说明书](doc/imageviewer-app-manual.md) | GUI 五种模式、菜单、查看/对比/批量/超分、快捷键、FAQ |
| [ImageViewLib 公开 API 使用说明](doc/imageviewlib-api.md) | `Mat`、格式体系、读写、转换、处理、GPU、日志与性能统计 |
| [ImageViewLib 格式说明](ImageViewLib/README.md) | 各格式的位宽、有效位深与平面布局 |
| [隐私策略](doc/privacy-policy.md) | 离线运行与个人信息说明 |
| [代码风格](doc/CODING_STYLE.md) | 命名、注释与代码约定 |

---

## 图像格式支持

支持 PNG、JPEG、BMP、GIF、TIFF、WebP、PPM/PGM/PBM、XBM/XPM、QOI、ICO/CUR、ICNS、DDS、KTX、HEIF/AVIF（可选）、Camera RAW（可选）等文件格式，以及 RGB、YUV、GRAY、BAYER 系列原始像素格式。实际可读/可写能力取决于编译时启用的第三方库。

格式枚举、读写能力查询、转换接口和完整格式说明请参见 [ImageViewLib 公开 API 使用说明](doc/imageviewlib-api.md)；GUI 中的格式选择、原始像素手动设置和批量处理请参见 [ImageViewer 用户使用说明书](doc/imageviewer-app-manual.md)。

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

基于 CMake 构建，支持 Windows（MSVC / MinGW）与 Linux（x64 / aarch64 交叉编译）。以 MinGW 为例：

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 8
```

前置要求、子模块同步、各平台编译步骤、可选功能（GIF/WebP/HEIF/RAW）、单元测试与绿色包打包等完整内容见 [编译指南](doc/build-guide.md)。

---

## 使用说明

### ImageViewApp (GUI)

菜单说明、查看/对比/批量转换/批量缩放/超分、快捷键和常见问题请参见
[ImageViewer 用户使用说明书](doc/imageviewer-app-manual.md)。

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

### YUV 色彩矩阵（BT.601 / BT.709 / BT.2020）

YUV 与 RGB 互转默认使用 BT.601（limited range），可通过环境变量或工作目录下的
`imageConfig.txt` 切换为 BT.709 / BT.2020；GUI 与命令行工具均不提供单独设置项。

```bash
# 环境变量（优先级最高）
IMAGE_YUV_COLOR_MATRIX=bt709 formattrans -i in.nv12 -s 1920x1080 --if NV12 --of RGB24 -o out.rgb
```

```ini
# imageConfig.txt（放在进程工作目录）
yuvColorMatrix=bt2020
```

取值：`bt601`（默认）、`bt709`、`bt2020`，大小写不敏感，也接受 `0`/`1`/`2`。
无效值自动回退到默认。注意这里的 `imageConfig.txt` 与工具参数用的 `--cfg <file>`
INI 配置是两个不同的文件。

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
- 遵循周边代码的命名与注释风格
- 详细约定见 [doc/CODING_STYLE.md](doc/CODING_STYLE.md)

---

## 隐私策略

本软件是完全离线的本地应用程序，不收集任何个人信息，不进行网络通信。详见 [隐私策略](doc/privacy-policy.md)。

---

## 许可证

本项目基于 [MIT License](LICENSE) 开源。

第三方库分别遵循其各自的许可证，详见各库的 `LICENSE` 文件。
