# ImageViewer 项目说明

本文是 ImageViewer 的整体项目介绍，帮助你在动手编译或使用之前快速了解项目定位、架构组成、插件机制、格式能力与构建方式。详细的目录结构、第三方依赖清单和操作说明见各节给出的链接，仓库根目录的 [README](../README.md) 始终与代码同步，可作为最权威的入口。

---

## 项目定位

ImageViewer 是一个**跨平台的图像查看与处理工具集**，完全本地离线运行，基于 C++17 与 CMake 构建，支持 Windows（MSVC / MinGW）与 Linux（x64 及 aarch64 交叉编译），MIT 开源。

一句话概括：**看得多（40+ 文件格式 + 原始像素格式）、比得准（PSNR/MD5/字节级对比）、走得远（CPU 全自研核心库 + 可选 GPU 插件加速），并且完全离线、开箱即用。**

它同时覆盖两类需求：

- **日常看图与批量处理** — 多窗口查看、异步加载、批量格式转换/缩放/重命名，绿色包解压即用；
- **检查与加速图像** — 面向图像质量评测、格式研究、HDR 内容处理这类"看图工具不管、专业软件又太重"的场景：原始像素长什么样、两种处理结果差多少、HDR 内容在 SDR 屏幕上如何呈现，以及超分/修复/水印这类交给可选 GPU 插件的重活。

它包含四个组成部分：

| 组成 | 形态 | 说明 |
|------|------|------|
| ImageViewApp | GUI 桌面程序 | 基于 Dear ImGui + OpenGL（GLFW）的图像查看器 |
| ImageViewLib | CPU 核心静态库 | 图像 I/O、`Mat` 容器、格式转换、缩放/旋转/降噪等，可嵌入其他 C++ 项目 |
| ImageViewUtils | 命令行工具集 | `formattrans`、`scale`、`rotate`、`imgproc`，适合脚本化与流水线集成 |
| ImageViewTest | 单元测试 | 基于 Google Test，通过 CTest 运行 |

GPU 图像处理（Anime4K 超分/修复/去模糊、文字水印、SDR↔HDR 色调映射、GPU 格式转换）**不包含在本仓库的二进制中**，由独立的进程外插件 [imagegl-plugin](https://github.com/OpenMediaSource/imagegl-plugin) 提供，通过 `ImageViewApp/plugins` 中的 C ABI 与线协议接入；插件运行在沙箱子进程中，崩溃不影响主程序，不装插件时其余功能照常可用。CPU 核心库仍内置 HDR→SDR 色调映射，打开 HDR 图片即可显示。

### 与同类工具的差异

| 维度 | ImageViewer | 常见看图工具 |
|------|-------------|--------------|
| 原始像素格式（YUV/RAW/BAYER dump） | 内置，含 NV12 Tiled | 罕见支持 |
| 图像质量对比（PSNR / MD5 / 字节级） | 内置 Compare 模式 | 少见 |
| HDR（PQ/HLG 解码 + SDR↔HDR 转换） | 解码与 HDR→SDR 内置；SDR→HDR 走插件 | 通常仅显示 |
| GPU 超分 / 修复 / 去模糊 | Anime4K 插件（可选，进程隔离） | 少见 |
| 部署形态 | 静态 CRT 绿色包，无运行库依赖 | 多为安装式或需要框架运行时 |
| 可编程扩展 | C ABI 插件 + 开源线协议契约 | 封闭或无 |

完整的三方对比（含开源与免费看图器两类）见 [README 对比章节](../README.md#与同类项目的对比)。

---

## 项目架构

```
┌─────────────────────────────────────────────────────┐
│                  ImageViewer                         │
├───────────────┬──────────────┬──────────────────────┤
│ ImageViewApp  │ ImageViewLib │  ImageViewUtils      │
│ (GUI 查看器)   │ (CPU 核心库)  │  (命令行工具)          │
├───────────────┴──────────────┴──────────────────────┤
│                ImageViewTest (单元测试)               │
└─────────────────────────────────────────────────────┘
        │ 进程外插件（可选，随 imagegl-plugin 单独发布）
        ▼
   imagegl-plugin（GPU 算子实现）
```

### ImageViewApp — GUI 图像查看器

覆盖查看、对比和多种批量/单图处理模式：

| 类别 | 模式 |
|------|------|
| 查看 | Viewer（多窗口）、Compare（字节 + PSNR/MSE/MD5） |
| 批量（CPU） | 批量格式转换、批量缩放、批量重命名 |
| 批量（插件） | 批量后处理、批量水印（Pro） |
| 单图加速（插件） | Upscale to 4K、Restore、SDR to HDR、HDR to SDR |

此外支持异步加载、缩放/平移、像素探针、EXIF 与文件信息面板、十六进制查看、中英文界面和性能统计。批量/水印/加速模式依赖进程外 imagegl 插件，插件缺失时对应菜单项置灰并给出查找路径与原因。

各模式与菜单的详细操作见 [ImageViewer GUI 功能说明](imageviewer-app-manual.md)；按使用价值介绍的核心能力见 [ImageViewer 特色功能说明](imageviewer-features.md)。

### ImageViewLib — 图像处理核心库

CPU 静态库，封装图像 I/O（含 Radiance HDR、SVG 栅格化与 10/12-bit HEIF/AVIF）、`Mat` 容器、格式体系、格式转换、缩放/旋转/降噪、直方图与 PSNR、EXIF 元数据、MD5、日志与性能统计。GPU/OpenGL 模块已迁出本库，由 imagegl-plugin 提供。

公开 API 见 [ImageViewLib 公开 API 使用说明](imageviewlib-api.md)，各格式的位宽与平面布局见 [ImageViewLib 格式说明](../ImageViewLib/README.md)。

### ImageViewUtils — 命令行工具

基于 ImageViewLib 的命令行图像处理工具集，包含 `formattrans`（格式转换）、`scale`（缩放）、`rotate`（旋转）和 `imgproc`（普通图片一站式处理）。三个工具仍接受 `--hw` 参数，但 GPU 加速已迁至 imagegl-plugin，当前会提示并回退到 CPU。

参数与示例见 [ImageViewUtils 命令行工具使用说明](imageviewutils-guide.md)。

### ImageViewTest — 单元测试

基于 Google Test 框架，覆盖 `Mat`、格式转换、编解码、HDR 色调映射、EXIF 元数据、批量作业路径规划与性能统计。GPU 专用套件（Anime4K、GL HDR→SDR、SDR→HDR）随 GPU 模块迁至 imagegl-plugin，CPU 构建不再编译。

见 [ImageViewTest 单元测试说明](imageviewtest-guide.md)。

---

## 插件与授权

GPU 相关功能由独立仓库发布，本仓库的绿色包**不包含**插件与许可证，打包脚本会移除并校验：

- 插件文件：`plugins/imagegl/imagegl_plugin.dll`（Linux 为 `libimagegl_plugin.so`），许可证 `imagegl_plugin.lic` 放在同级目录。
- 沙箱宿主：绿色包内自带 `ivplugin-host`（Windows 为 `ivplugin-host.exe`），负责以独立进程加载插件。
- 查找顺序：`<exe>/plugins/imagegl/` → `<exe>/plugins/` → `<exe>/`，以及在 `<exe>/` 下一层子目录中的同名布局；`Image Accelerate` 与 `Plugin` 菜单会显示实际查找结果和失败原因。
- 本地开发可用 `-DIMAGEVIEWER_PLUGIN_DLL=...` 与 `-DIMAGEVIEWER_PLUGIN_LICENSE=...` 在构建后暂存插件，仅用于自测。

插件的分层架构、C ABI、线协议与共享内存传输见 [插件方案设计](imageviewer-plugin-design.md)。

---

## 图像格式支持

支持 PNG、JPEG、BMP、GIF、TIFF、TGA、PSD、WebP、PPM/PGM/PBM、XBM/XPM、QOI、ICO/CUR、ICNS、DDS、KTX、Radiance HDR、SVG、HEIF/AVIF（可选）、Camera RAW（可选）等文件格式，以及 RGB、YUV、GRAY、BAYER 系列原始像素格式。实际可读/可写能力取决于编译时启用的第三方库。

- 只读格式：ICO/CUR、ICNS、DDS（未压缩 + DXT1/3/5）、KTX（KTX1 未压缩子集）、Radiance `.hdr`、SVG（按固有尺寸栅格化为 RGBA）、PSD（仅合成图，不保留图层）；HEIF/HEIC 仅解码，AVIF 可写 8-bit 与 10/12-bit。
- 多帧读取：GIF 与多页 TIFF 可通过 `ImReadAll()` 取全部帧；原生多帧原始像素文件可在图像窗口 `Operation > Split Frames...` 中按帧拆分。
- 高比特深度：10/12-bit HEIF/AVIF 通过 `ImageBuffer` + `ReadFrame16()` 保留精度；常规 `ImRead()` 返回 8-bit 显示数据（HDR 会自动做色调映射）。

---

## 编译与发布

基于 CMake 构建，支持 Windows（MSVC / MinGW）、Linux（x64）与 Linux aarch64 交叉编译。主要构建目标：

| 目标 | 产物 |
|------|------|
| `ImageViewApp` | GUI（插件运行时来自 `ivplugin-client` 子模块） |
| `ImageView` | CPU 核心静态库 |
| `formattrans` / `scale` / `rotate` / `imgproc` | 命令行工具 |
| `ImageViewTest` | 单元测试 |
| `package_ImageViewApp_portable` | 绿色包（App + CLI + 沙箱宿主，不含插件与许可证） |

以 MinGW 为例：

```bash
git submodule update --init --recursive
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ImageViewApp ivplugin-host --parallel 8
```

Windows MSVC 构建使用静态 CRT，绿色包不依赖 `VCRUNTIME140.dll`、`MSVCP140.dll` 或 VC++ Redistributable。完整的工具链要求、各平台命令与打包流程见 [编译指南](build-guide.md)。

CI 与发布：`.github/workflows/ci.yml` 在 push/PR 上执行 Windows MSVC x64 与 Linux GCC x64 的 configure/build/ctest；`.github/workflows/release.yml` 在推送 `vX.Y.Z` 标签时校验标签与 `app/version.h` 一致，并打包绿色包。

---

## 文档导航

| 文档 | 内容 |
|------|------|
| [ImageViewer 特色功能说明](imageviewer-features.md) | 按使用价值介绍核心能力与典型场景 |
| [ImageViewer GUI 功能说明](imageviewer-app-manual.md) | GUI 各模式、菜单、查看/对比/批量/水印/帧拆分、快捷键 |
| [编译指南](build-guide.md) | 构建目标列表、各平台编译、WSL 构建、可选功能与打包 |
| [ImageViewLib 公开 API 使用说明](imageviewlib-api.md) | `Mat`、格式体系、读写、转换、处理、HDR、元数据 |
| [插件方案设计](imageviewer-plugin-design.md) | 分层架构、C ABI 与线协议、共享内存 arena、性能实测 |
| [ImageViewUtils 命令行工具使用说明](imageviewutils-guide.md) | formattrans/scale/rotate/imgproc 参数与示例 |
| [ImageViewTest 单元测试说明](imageviewtest-guide.md) | 测试结构、构建、CTest、过滤与覆盖范围 |
| [第三方许可证与商业使用](licenses.md) | 依赖清单、许可证义务与发布检查清单 |
| [隐私策略](privacy-policy.md) | 离线运行与个人信息说明 |
| [代码风格](CODING_STYLE.md) | 命名、注释与代码约定 |

---

## 许可证与贡献

本项目基于 [MIT License](../LICENSE) 开源，允许商业使用、修改和再分发；第三方库分别遵循其各自的许可证，均允许商业使用，部分 LGPL / MPL 组件附带源码公开或可重链接义务，完整清单见 [第三方许可证与商业使用说明](licenses.md)。

欢迎任何形式的贡献（Bug 报告、文档改进、功能实现、单元测试、UI/UX 优化），流程与代码风格约定见 [README 参与贡献](../README.md#参与贡献) 与 [代码风格](CODING_STYLE.md)。

本软件是完全离线的本地应用程序，不收集任何个人信息，不进行网络通信，详见 [隐私策略](privacy-policy.md)。
