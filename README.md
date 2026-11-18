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

基于 **Dear ImGui** + **OpenGL**（GLAD + GLFW）的跨平台桌面图像查看器，提供查看、对比、批量格式转换、批量缩放、超分（Anime4K 4K）、修复（Anime4K Restore）和 SDR 转 HDR 七种模式，支持多窗口、异步加载、缩放/平移、像素探针、十六进制查看和中英文界面。

完整安装、操作流程、快捷键和常见问题见 [ImageViewer 用户手册](doc/imageviewer-user-manual.md)。

### ImageViewLib — 图像处理核心库

静态库，封装图像 I/O、`Mat` 容器、格式体系、格式转换、缩放/旋转/降噪、GPU 加速、日志与性能统计。

公开 API、头文件清单、错误码和调用示例见 [ImageViewLib 公开 API 使用说明](doc/imageviewlib-api.md)；各格式的位宽与平面布局见 [ImageViewLib 格式说明](ImageViewLib/README.md)。

### ImageViewUtils — 命令行工具

基于 ImageViewLib 的命令行图像处理工具集，包含 `formattrans`（格式转换）、`scale`（缩放）、`rotate`（旋转）和 `imgproc`（普通图片一站式处理）。

参数、示例、INI 配置与 GPU 说明见 [ImageViewUtils 命令行工具使用说明](doc/imageviewutils-guide.md)。

### ImageViewTest — 单元测试

基于 Google Test 框架的单元测试项目，覆盖 `Mat`、格式转换、编解码、GPU 路径与性能统计。

构建、运行、过滤与覆盖范围见 [ImageViewTest 单元测试说明](doc/imageviewtest-guide.md)。

---

## 界面预览

### ImageViewer — 主界面

![ImageViewer 主界面](resource/res/main-window.JPG)

---

## 版本与授权（基础版 / 专业版）

ImageViewer 使用单一安装包，通过离线激活码切换版本。基础版保留查看器、单图格式转换、缩放、去噪以及批量格式转换和批量缩放（全部使用 CPU），禁用 GPU 加速与图像加速；专业版额外解锁 GPU 加速与图像加速（Upscale to 4K / Restore / SDR to HDR / HDR to SDR）。

激活入口：`Help > License / Activate Pro`。完整功能对照与激活步骤见 [基础版/专业版与离线授权说明](doc/edition-guide.md)。

---

## 文档导航

| 文档 | 内容 |
|------|------|
| [ImageViewer 用户手册（GUI + 命令行）](doc/imageviewer-user-manual.md) | 安装启动、查看/对比/单图/批量/图像加速、授权、CLI、快捷键、FAQ |
| [编译指南](doc/build-guide.md) | 构建目标列表、构建系统、各平台编译、WSL 构建 Linux 包、可选功能、单元测试与绿色包打包 |
| [基础版/专业版与离线授权说明](doc/edition-guide.md) | 版本功能对照、激活步骤、常见问题 |
| [开发者激活流程（内部）](doc/activation-guide.md) | 离线许可证机制、Machine ID、签名工具构建、激活码签发、部署与排查；不随用户文档发布 |
| [ImageViewer GUI 功能说明](doc/imageviewer-app-manual.md) | GUI 八种模式、菜单、查看/对比/批量/图像加速、快捷键（部分内容可能滞后） |
| [ImageViewLib 公开 API 使用说明](doc/imageviewlib-api.md) | `Mat`、格式体系、读写、转换、处理、GPU、日志与性能统计 |
| [ImageViewUtils 命令行工具使用说明](doc/imageviewutils-guide.md) | formattrans/scale/rotate/imgproc 参数、示例、INI 配置与色彩矩阵 |
| [ImageViewTest 单元测试说明](doc/imageviewtest-guide.md) | 测试结构、构建、CTest、过滤与覆盖范围 |
| [ImageViewLib 格式说明](ImageViewLib/README.md) | 各格式的位宽、有效位深与平面布局 |
| [隐私策略](doc/privacy-policy.md) | 离线运行与个人信息说明 |
| [代码风格](doc/CODING_STYLE.md) | 命名、注释与代码约定 |

---

## 图像格式支持

支持 PNG、JPEG、BMP、GIF、TIFF、TGA、PSD、WebP、PPM/PGM/PBM、XBM/XPM、QOI、ICO/CUR、ICNS、DDS、KTX、HEIF/AVIF（可选）、Camera RAW（可选）等文件格式，以及 RGB、YUV、GRAY、BAYER 系列原始像素格式。实际可读/可写能力取决于编译时启用的第三方库。HEIC 当前仅支持读取；PSD 仅解码合成图，不保留图层。

格式枚举、读写能力查询、转换接口和完整格式说明请参见 [ImageViewLib 公开 API 使用说明](doc/imageviewlib-api.md)；GUI 中的格式选择、原始像素手动设置和批量处理请参见 [ImageViewer 用户手册](doc/imageviewer-user-manual.md)。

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
│   │   ├── imageheif.h / .cpp      # HEIF/AVIF 解码、AVIF 编码 (libheif, 可选)
│   │   ├── imageraw.h / .cpp       # Camera RAW 解码 (LibRaw, 可选)
│   │   ├── imageqoi.h / .cpp       # QOI 编解码（原生）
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
│   ├── rotate/
│   │   └── rotate.cpp              # 图像旋转工具
│   └── imgproc/
│       └── imgproc.cpp             # 一站式图片处理工具
│
├── ImageViewTest/                  # 单元测试
│   ├── CMakeLists.txt
│   ├── gtest/                      # Google Test 子模块（v1.18.0）
│   └── UnitTest/
│       └── src/
│           ├── main.cpp
│           ├── testTransferFunc.cpp
│           ├── testImageCore.cpp   # Mat 所有权 / PPM / TIFF / ImRead 回归
│           ├── testImageFormats.cpp # TGA/QOI/PSD/ICO/ICNS/DDS/KTX
│           ├── testImageEval.cpp   # 直方图 / PSNR
│           ├── testAnime4K.cpp     # GPU 缩放/降噪/修复/后处理
│           ├── testPerfStat.cpp    # 性能统计 / Perfetto trace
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

| 库 | 版本 | 用途 | 许可 | 商业使用 |
|----|------|------|------|----------|
| [Dear ImGui](https://github.com/ocornut/imgui) | v1.62+ | GUI 框架 | MIT | 允许 |
| [GLAD2](https://github.com/Dav1dde/glad) | 0.1.36 | OpenGL 函数加载 | MIT | 允许 |
| [GLFW](https://github.com/glfw/glfw) | 3.4 | 窗口与 OpenGL 上下文管理 | Zlib | 允许 |
| [Eigen](https://eigen.tuxfamily.org/) | 3.x | 线性代数 / 矩阵运算 | MPL-2.0 | 允许（修改文件需公开） |
| [stb](https://gitee.com/OpenMedia/stb) | v2.30 (子模块) | 图像编解码 (PNG/JPEG/BMP/HDR) | MIT / Public Domain | 允许 |
| [TinyTIFF](https://github.com/jkriege2/TinyTIFF) | 4.0.1 | TIFF 读写 | LGPL-3.0 | 允许（静态链接需可重链接） |
| [libwebp](https://github.com/webmproject/libwebp) | v1.6.0 | WebP 编解码 | BSD-3-Clause | 允许 |
| [libheif](https://github.com/strukturag/libheif) | v1.23.0 | HEIF/AVIF 编解码 | LGPL-3.0 | 允许（静态链接需可重链接） |
| [libde265](https://github.com/strukturag/libde265) | v0.1-2549 | HEVC 解码（libheif 依赖） | LGPL-3.0 | 允许（静态链接需可重链接） |
| [aom](https://aomedia.googlesource.com/aom) | latest | AV1 编解码（libheif 依赖） | BSD-2-Clause + PATENTS | 允许 |
| [giflib](https://giflib.sourceforge.net/) | latest | GIF 读写 | MIT | 允许 |
| [LibRaw](https://github.com/LibRaw/LibRaw) | 0.22.0 | Camera RAW 解码 | LGPL-2.1 / CDDL-1.0 | 允许（LGPL 需可重链接） |
| [nanosvg](https://github.com/memononen/nanosvg) | latest | SVG 解析 | Zlib | 允许 |
| [Tiny JPEG Encoder](https://github.com/serge-rgb/TinyJPEG) | latest | JPEG 编码 | Public Domain | 允许 |
| [Anime4K](https://github.com/bloc97/Anime4K) | latest | 超分着色器 | MIT | 允许 |
| [Google Test](https://gitee.com/open-linux/googletest) | v1.18.0（子模块） | 单元测试框架 | BSD-3-Clause | 允许（仅测试） |
| [imageinfo](https://github.com/xiaozhuai/imageinfo) | latest | 图像格式探测 | MIT | 允许 |
| [dirent](https://github.com/tronkko/dirent) | latest | 目录遍历 | MIT | 允许 |

> 上述组件均允许商业使用。分发二进制时须保留版权与许可声明，并履行 LGPL / MPL 等相应义务；完整清单、版本与合规操作见 [第三方许可证与商业使用说明](doc/licenses.md)。

---

## 编译指南

基于 CMake 构建，支持 Windows（MSVC / MinGW）与 Linux（x64 / aarch64 交叉编译）。常用目标为 `ImageViewApp`（GUI）、`ImageViewTest`（测试）和 `package_ImageViewApp_portable`（绿色包）。以 MinGW 为例：

```bash
git submodule update --init --recursive
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ImageViewApp --parallel 8
```

Windows MSVC 构建使用静态 CRT，绿色包不依赖 `VCRUNTIME140.dll`、`MSVCP140.dll` 或 VC++ Redistributable。构建目标列表、工具链要求、各平台命令、可选功能、测试与打包见 [编译指南](doc/build-guide.md)。Linux 包也可在 WSL 2 中构建，步骤见 [WSL 构建 Linux 版本](doc/build-guide.md#wsl-构建-linux-版本)。

---

## 使用说明

- GUI 与命令行：查看/对比/单图/批量/图像加速、授权、CLI 参数与快捷键见 [ImageViewer 用户手册](doc/imageviewer-user-manual.md)。
- 命令行工具：`formattrans`、`scale`、`rotate`、`imgproc` 的参数与示例见 [ImageViewUtils 命令行工具使用说明](doc/imageviewutils-guide.md)。
- 单元测试：构建、CTest、过滤与覆盖范围见 [ImageViewTest 单元测试说明](doc/imageviewtest-guide.md)。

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

本项目基于 [MIT License](LICENSE) 开源，允许商业使用、修改和再分发；分发时请保留版权与许可声明。

第三方库分别遵循其各自的许可证，均允许商业使用；部分 LGPL / MPL 组件附带源码公开或可重链接义务。完整清单与合规说明见 [第三方许可证与商业使用说明](doc/licenses.md)。
