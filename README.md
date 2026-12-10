# ImageViewer

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++ Standard](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![Build System](https://img.shields.io/badge/build-CMake-green.svg)](https://cmake.org/)

**ImageViewer 是一个跨平台（Windows / Linux）的开源图像查看与处理工具集**：一套软件里同时有 GUI 图像查看器、批量处理工具、命令行工具和一个可复用的 C++ 图像处理核心库。它既能当日常看图工具用，也面向图像质量评测、格式研究和 HDR 内容处理这类"看图工具不管、专业软件又太重"的场景。

一句话概括：**看得多（40+ 文件格式 + 原始像素格式）、比得准（PSNR/MD5/字节级对比）、走得远（CPU 全自研核心库 + 可选 GPU 插件加速），并且完全离线、开箱即用。**

---

## 目录

- [核心特色](#核心特色)
- [与同类项目的对比](#与同类项目的对比)
- [项目架构](#项目架构)
- [插件与授权](#插件与授权)
- [界面预览](#界面预览)
- [文档导航](#文档导航)
- [图像格式支持](#图像格式支持)
- [目录结构](#目录结构)
- [第三方依赖](#第三方依赖)
- [编译指南](#编译指南)
- [使用说明](#使用说明)
- [参与贡献](#参与贡献)
- [隐私策略](#隐私策略)
- [许可证](#许可证)

---

## 核心特色

- **📷 格式覆盖远超一般看图工具** — 除 PNG/JPEG/WebP/HEIF/AVIF/TIFF/GIF 等常见格式外，还支持 **RGB / YUV / GRAY / BAYER 原始像素数据**（含 NV12 Tiled）、Camera RAW、DDS / KTX、Radiance HDR、SVG、PSD。做编解码调试、算法验证时不再需要专门写解析脚本。
- **🔬 工程级图像对比** — Compare 模式提供 A/B 同窗对比、字节级十六进制查看、**PSNR / MSE / MD5** 一键计算，是评估转码、缩放、色彩矩阵差异的直接工具。
- **🌗 HDR 全链路** — 解码 10/12-bit PQ/HLG HEIF/AVIF 保留精度，CPU 核心库内置 HDR→SDR 色调映射（打开 HDR 图片即得可显示结果）；SDR→HDR 与 HDR→SDR 单图加速由可选插件提供。
- **⚡ 可选的 GPU 加速** — Anime4K 超分（Upscale to 4K）、Restore 修复、去模糊、批量水印由独立插件提供；插件运行在**沙箱子进程**中，崩溃不影响主程序，不装插件时全部功能照常可用、菜单自动置灰。
- **🧰 批量 + 命令行** — 批量格式转换、批量缩放、批量重命名开箱即用；另有 `formattrans` / `scale` / `rotate` / `imgproc` 四个命令行工具，方便脚本化与流水线集成。
- **📦 绿色便携、无运行库依赖** — MSVC 静态 CRT 编译，绿色包不需要安装 VC++ Redistributable，解压即用；支持 Linux x64 与 ARM64 交叉编译。
- **🔒 完全离线** — 不联网、不收集任何数据、无广告无升级弹窗，行为可审计（MIT 开源）。
- **🧱 可复用的核心库** — `ImageViewLib` 提供 类 OpenCV API 的 `Mat`、统一格式枚举与能力查询、零拷贝 `ImageBuffer`、EXIF 元数据与性能统计，可以直接嵌入你自己的 C++ 项目。

---

## 与同类项目的对比

| 维度 | ImageViewer | 常见开源看图器<br>(ImageGlass / nomacs 等) | 常见免费看图器<br>(IrfanView / Honeyview 等) |
|------|-------------|--------------------------------------------|----------------------------------------------|
| 许可 | MIT，完整 C++ 源码可复用 | 开源 | 多为闭源，免费但不可复用源码 |
| 平台 | Windows + Linux（x64 / ARM64 交叉编译） | 多为 Windows 为主 | 以 Windows 为主 |
| 原始像素格式（YUV/RAW/BAYER dump） | ✅ 内置，含 NV12 Tiled | ❌ 罕见支持 | ⚠️ 少数需插件且选项有限 |
| 图像质量对比（PSNR / MD5 / 字节级） | ✅ 内置 Compare 模式 | ❌ | ❌ |
| HDR（PQ/HLG 解码 + SDR↔HDR 转换） | ✅ 解码与 HDR→SDR 内置；SDR→HDR 走插件 | ⚠️ 通常仅显示 | ⚠️ 通常仅显示 |
| GPU 超分 / 修复 / 去模糊 | ✅ Anime4K 插件（可选，进程隔离） | ❌ | ❌ |
| 绿色包无运行库依赖 | ✅ 静态 CRT，解压即用 | ⚠️ 通常需要框架运行时 | ⚠️ 安装式为主 |
| 隐私 | ✅ 完全离线、零遥测 | ✅ | ⚠️ 部分带联网组件 |
| 可编程扩展（C ABI 插件 + 线协议） | ✅ 契约开源，第三方可实现自己的插件 | ❌ | ⚠️ 封闭插件体系 |

定位差异：通用看图工具解决"打开图片"；ImageViewer 在此之上解决"**检查**图片"——原始数据长什么样、两种处理结果差多少、HDR 内容在 SDR 屏幕上如何呈现，以及"**加速**图片"——超分、修复、批量水印这类重活交给可选的 GPU 插件。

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

基于 **Dear ImGui** + **OpenGL**（GLFW）的跨平台桌面图像查看器，覆盖查看、对比和九种批量/单图处理模式：

| 类别 | 模式 |
|------|------|
| 查看 | Viewer（多窗口）、Compare（字节 + PSNR/MSE/MD5） |
| 批量（CPU） | 批量格式转换、批量缩放、批量重命名 |
| 批量（插件） | 批量后处理、批量水印（Pro） |
| 单图加速（插件） | Upscale to 4K、Restore、SDR to HDR、HDR to SDR |

此外支持异步加载、缩放/平移、像素探针、EXIF 与文件信息面板、十六进制查看、中英文界面和性能统计。批量/水印/加速模式依赖进程外 imagegl 插件，插件缺失时对应菜单项置灰并给出查找路径与原因。

项目整体介绍见 [ImageViewer 项目说明](doc/imageviewer-overview.md)。插件的分层架构、C ABI、线协议与共享内存传输见 [插件方案设计](doc/imageviewer-plugin-design.md)。

### ImageViewLib — 图像处理核心库

CPU 静态库，封装图像 I/O（含 Radiance HDR、SVG 栅格化与 10/12-bit HEIF/AVIF）、`Mat` 容器、格式体系、格式转换、缩放/旋转/降噪、直方图与 PSNR、EXIF 元数据、MD5、日志与性能统计。GPU/OpenGL 模块已迁出本库，由 imagegl-plugin 提供。

公开 API、头文件清单、错误码和调用示例见 [ImageViewLib 公开 API 使用说明](doc/imageviewlib-api.md)；各格式的位宽与平面布局见 [ImageViewLib 格式说明](ImageViewLib/README.md)。

### ImageViewUtils — 命令行工具

基于 ImageViewLib 的命令行图像处理工具集，包含 `formattrans`（格式转换）、`scale`（缩放）、`rotate`（旋转）和 `imgproc`（普通图片一站式处理）。三个工具仍接受 `--hw` 参数，但 GPU 加速已迁至 imagegl-plugin，当前会提示并回退到 CPU。

参数、示例与 INI 配置见 [ImageViewUtils 命令行工具使用说明](doc/imageviewutils-guide.md)。

### ImageViewTest — 单元测试

基于 Google Test 框架的单元测试项目，覆盖 `Mat`、格式转换、编解码、HDR 色调映射、EXIF 元数据、批量作业路径规划与性能统计。GPU 专用套件（Anime4K、GL HDR→SDR、SDR→HDR）随 GPU 模块迁至 imagegl-plugin，CPU 构建不再编译。

构建、运行、过滤与覆盖范围见 [ImageViewTest 单元测试说明](doc/imageviewtest-guide.md)。

---

## 插件与授权

GPU 相关功能不包含在本仓库的二进制中，由独立仓库发布：

- 插件文件：`plugins/imagegl/imagegl_plugin.dll`（Linux 为 `libimagegl_plugin.so`），许可证 `imagegl_plugin.lic` 放在同级目录。
- 沙箱宿主：绿色包内自带 `ivplugin-host`（Windows 为 `ivplugin-host.exe`），负责以独立进程加载插件。
- 查找顺序：`<exe>/plugins/imagegl/` → `<exe>/plugins/` → `<exe>/`，以及在 `<exe>/` 下一层子目录中的同名布局；`Image Accelerate` 与 `Plugin` 菜单会显示实际查找结果和失败原因。
- 本地开发可用 `-DIMAGEVIEWER_PLUGIN_DLL=...` 与 `-DIMAGEVIEWER_PLUGIN_LICENSE=...` 在构建后暂存插件，仅用于自测；绿色包**不包含**插件与许可证，打包脚本会移除并校验。

插件是否可用决定 `Image Accelerate`、`Batch > Batch Post-process`、`Batch > Batch Watermark (Pro)` 以及图像窗口 `Operation > Deblur...` 是否可点。

---

## 界面预览

### ImageViewer — 主界面

![ImageViewer 主界面](resource/res/main-window.JPG)

---

## 文档导航

| 文档 | 内容 |
|------|------|
| [ImageViewer 项目说明](doc/imageviewer-overview.md) | 项目定位、架构组成、插件机制、格式能力与构建方式总览 |
| [ImageViewer 特色功能说明](doc/imageviewer-features.md) | 按使用价值介绍核心能力与典型场景 |
| [编译指南](doc/build-guide.md) | 构建目标列表、构建系统、各平台编译、WSL 构建 Linux 包、可选功能、单元测试与绿色包打包 |
| [ImageViewer GUI 功能说明](doc/imageviewer-app-manual.md) | GUI 各模式、菜单、查看/对比/批量/水印/帧拆分、快捷键与截图清单 |
| [ImageViewLib 公开 API 使用说明](doc/imageviewlib-api.md) | `Mat`、格式体系、读写、转换、处理、HDR、元数据、日志与性能统计 |
| [插件方案设计（进程外插件与零拷贝）](doc/imageviewer-plugin-design.md) | 分层架构、C ABI 与线协议、共享内存 arena、线程与错误模型、性能实测 |
| [ImageViewUtils 命令行工具使用说明](doc/imageviewutils-guide.md) | formattrans/scale/rotate/imgproc 参数、示例、INI 配置与色彩矩阵 |
| [ImageViewTest 单元测试说明](doc/imageviewtest-guide.md) | 测试结构、构建、CTest、过滤与覆盖范围 |
| [ImageViewLib 格式说明](ImageViewLib/README.md) | 各格式的位宽、有效位深与平面布局 |
| [第三方许可证与商业使用](doc/licenses.md) | 依赖清单、许可证义务与发布检查清单 |
| [隐私策略](doc/privacy-policy.md) | 离线运行与个人信息说明 |
| [代码风格](doc/CODING_STYLE.md) | 命名、注释与代码约定 |

---

## 图像格式支持

支持 PNG、JPEG、BMP、GIF、TIFF、TGA、PSD、WebP、PPM/PGM/PBM、XBM/XPM、QOI、ICO/CUR、ICNS、DDS、KTX、Radiance HDR、SVG、HEIF/AVIF（可选）、Camera RAW（可选）等文件格式，以及 RGB、YUV、GRAY、BAYER 系列原始像素格式。实际可读/可写能力取决于编译时启用的第三方库。

- 只读格式：ICO/CUR、ICNS、DDS（未压缩 + DXT1/3/5）、KTX（KTX1 未压缩子集）、Radiance `.hdr`、SVG（按固有尺寸栅格化为 RGBA）、PSD（仅合成图，不保留图层）；HEIF/HEIC 仅解码，AVIF 可写 8-bit 与 10/12-bit。
- 多帧读取：GIF 与多页 TIFF 可通过 `ImReadAll()` 取全部帧；原生多帧原始像素文件可在图像窗口 `Operation > Split Frames...` 中按帧拆分。
- 高比特深度：10/12-bit HEIF/AVIF 通过 `ImageBuffer` + `ReadFrame16()` 保留精度；常规 `ImRead()` 返回 8-bit 显示数据（HDR 会自动做色调映射）。

格式枚举、读写能力查询、转换接口和完整格式说明请参见 [ImageViewLib 公开 API 使用说明](doc/imageviewlib-api.md)；GUI 中的格式选择、原始像素手动设置和批量处理请参见 [ImageViewer GUI 功能说明](doc/imageviewer-app-manual.md)。

---

## 目录结构

```
ImageViewer/
├── CMakeLists.txt                  # 顶层配置：解析 version.h、静态 CRT、子项目入口
├── cmake/                          # CMake 辅助脚本
│   ├── config.cmake                # 构建时间与配置脚本
│   ├── package.cmake               # 绿色包打包脚本（移除并校验插件）
│   └── aarch64-linux-gnu.cmake     # Linux ARM64 交叉编译工具链
├── docker/                         # Linux 构建镜像与脚本
├── AGENTS.md                       # 面向 AI/自动化代理的仓库指引
├── LICENSE                         # MIT 许可证
├── README.md
│
├── ImageViewApp/                   # GUI 应用程序
│   ├── CMakeLists.txt              # App、imgui、插件运行时与沙箱目标
│   ├── config.h.in                 # 构建配置模板
│   ├── app/
│   │   ├── app.h / app.cpp         # 应用上下文、主菜单、模式调度、查看/对比/批量面板
│   │   ├── main.cpp                # GLFW + OpenGL3 入口
│   │   ├── version.h               # 产品版本号唯一来源（主/次/修订）
│   │   ├── i18n.h / i18n.cpp       # 多语言支持
│   │   ├── image_gl.h / .cpp       # 图像纹理上传（UI 线程）
│   │   ├── image_loader.h / .cpp   # 异步解码、探测与元数据解析
│   │   ├── image_job.h / .cpp      # 批量格式转换/缩放/后处理作业
│   │   ├── job_base.h / .cpp       # 作业状态机基类
│   │   ├── job_utils.h / .cpp      # 输出路径、扩展名与重命名模板（可单测）
│   │   ├── format_scope.h / .cpp   # 原始格式按族分组选择
│   │   ├── compare.h / compare.cpp # 对比模式（A/B 十六进制、PSNR、MD5）
│   │   ├── batch_convert.*         # 批量格式转换面板
│   │   ├── batch_scale.*           # 批量缩放面板（可选 GPU 与后处理）
│   │   ├── batch_post.*            # 批量后处理面板（插件）
│   │   ├── batch_rename.*          # 批量重命名面板
│   │   ├── batch_watermark.*       # 批量水印面板（Pro）
│   │   ├── rename_job.h / .cpp     # 重命名规划、预览与执行
│   │   ├── split.h / split.cpp     # 帧拆分面板
│   │   ├── split_job.h / .cpp      # 帧拆分作业
│   │   ├── scale_job.*             # 单图缩放作业
│   │   ├── denoise_job.*           # 单图去噪作业（CPU）
│   │   ├── deblur_job.*            # 单图去模糊作业（插件）
│   │   ├── watermark_job.*         # 批量水印作业（插件）
│   │   ├── superres.* / superres_job.*   # Upscale to 4K
│   │   ├── restore.* / restore_job.*     # Restore
│   │   ├── sdr2hdr.* / sdr2hdr_job.*     # SDR to HDR
│   │   └── hdr2sdr.* / hdr2sdr_job.*     # HDR to SDR
│   ├── res/
│   │   └── i18n_zh_CN.lang         # 中文翻译文件（key=value）
│   ├── imgui/                      # Dear ImGui 子模块
│   ├── uitools/                    # ImGui 控件（独立于 imgui 子模块）
│   │   ├── imGuiFileDialog/        # 文件/目录对话框
│   │   ├── zoomableImage/          # 可缩放图像控件
│   │   ├── memoryEditor/           # 十六进制内存编辑器
│   │   ├── imgInspect/             # 像素探针
│   │   ├── imGuiNotify/            # Toast 通知
│   │   ├── imSpinnerBar/           # 加载进度条
│   │   ├── imTriggerBtn/           # 触发式按钮
│   │   ├── textEditor/             # 文本编辑器
│   │   └── ImGuiFD/                # 文件拖放回调
│   └── plugins/                    # 进程外插件宿主（全部来自第三方仓库）
│       ├── image-plugin-sdk/       # C ABI + 线协议契约（子模块，sdk-v1.1.0）
│       ├── ivplugin-client/        # 客户端运行时 imageplugin_runtime（子模块）
│       └── ivplugin-host/          # 沙箱 ivplugin-host 与 ivplugin-bench（子模块）
│
├── ImageViewLib/                   # CPU 图像处理核心库
│   ├── CMakeLists.txt
│   ├── README.md                   # 像素格式位宽与平面布局
│   ├── common/
│   │   ├── imagedefines.h          # 平台宏、统一错误码、通用定义
│   │   ├── imagebuffer.h           # 零拷贝 ImageBuffer（8/16-bit、stride）
│   │   └── imagecolorinfo.h        # NCLX / HDR 颜色元数据
│   ├── image/                      # 图像核心
│   │   ├── image.h / image.cpp     # Mat 类（类 OpenCV API）
│   │   ├── imageformat.h / .cpp    # 格式枚举、能力与扩展名
│   │   ├── imagecal.h / .cpp       # FFT / IFFT
│   │   ├── imagepixel.h / .cpp     # 逐像素读写
│   │   ├── imagemetadata.h / .cpp  # EXIF/GPS 数据模型与 ImReadMetaData
│   │   ├── imagergb.cpp            # RGB 格式转换
│   │   ├── imageyuv.cpp            # YUV 格式转换
│   │   └── imagebayer.cpp          # BAYER 转换
│   ├── io/                         # 图像文件读写
│   │   ├── imageio.h / .cpp        # I/O 调度器（Reader/Writer、ImageBuffer）
│   │   ├── imageinfo.h             # 格式探测
│   │   ├── imagemetareader.h / .cpp# JPEG/PNG/TIFF 的 EXIF 容器扫描
│   │   ├── imagehdr.h / .cpp       # Radiance 解码与 CPU HDR→SDR 色调映射
│   │   ├── imagesvg.h / .cpp       # SVG 栅格化（nanosvg）
│   │   ├── imagegif.h / .cpp       # GIF 编解码（多帧，giflib）
│   │   ├── imageppm.h / .cpp       # PPM/PGM/PBM
│   │   ├── imagetiff.h / .cpp      # TIFF 编解码（多页）
│   │   ├── imagexpm.h / .cpp       # XBM/XPM
│   │   ├── imagewebp.h / .cpp      # WebP（libwebp）
│   │   ├── imageheif.h / .cpp      # HEIF/AVIF（libheif）
│   │   ├── imageheifhdr.cpp        # 10/12-bit PQ/HLG 读取
│   │   ├── imageraw.h / .cpp       # Camera RAW（LibRaw）
│   │   ├── imageqoi.h / .cpp       # QOI
│   │   ├── imageico.h / .cpp       # ICO/CUR
│   │   ├── imageicns.h / .cpp      # ICNS
│   │   ├── imagedds.h / .cpp       # DDS（未压缩 + DXT1/3/5）
│   │   ├── imagektx.h / .cpp       # KTX（KTX1 未压缩子集）
│   │   ├── tinyjpg.h / .cpp        # Tiny JPEG 编码器
│   │   ├── fortify_shims.c         # MinGW fortify 桩 / MSVC close() 兼容
│   │   └── 子模块：stb、nanosvg、tinytiff、giflib、libwebp、libheif（含 libde265、aom）、libraw
│   ├── process/                    # 图像处理（全 CPU）
│   │   ├── imagefmttrans.h / .cpp  # 格式转换调度
│   │   ├── imagecstrans.h / .cpp   # sRGB ↔ XYZ
│   │   ├── imagecolormatrix.h      # YUV 矩阵与 HDR 选项解析
│   │   ├── imagescale.h / .cpp     # 缩放
│   │   ├── imagerotate.h / .cpp    # 旋转
│   │   ├── imagedenoise.h / .cpp   # 去噪
│   │   ├── imageprocess.h          # Scale/Rotate/Denoise 接口
│   │   └── imagecommon.h / .cpp    # 缓冲区校验与采样辅助
│   ├── utils/
│   │   ├── imageeval.h / .cpp      # 直方图、PSNR
│   │   ├── imageutils.h / .cpp     # 路径、文件大小、MD5、时间
│   │   ├── md5.h / .cpp            # MD5 实现
│   │   ├── perfstat.h / .cpp       # 计时统计、事件与 Perfetto/Chrome trace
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
│   ├── formattrans/formatrans.cpp  # 格式转换
│   ├── scale/scale.cpp             # 缩放
│   ├── rotate/rotate.cpp           # 旋转
│   └── imgproc/imgproc.cpp         # 一站式图片处理
│
├── ImageViewTest/                  # 单元测试
│   ├── CMakeLists.txt
│   ├── gtest/                      # Google Test 子模块（v1.18.0）
│   └── UnitTest/
│       ├── CMakeLists.txt          # 4 个 CTest 项；排除 GPU 专用源文件
│       └── src/
│           ├── main.cpp / test.h / testdata.h / testdef.h
│           ├── testImageCore.cpp       # Mat 所有权 / PPM / TIFF / ImRead 回归
│           ├── testImageFormats.cpp    # TGA/QOI/PSD/ICO/ICNS/DDS/KTX/NV12 Tiled
│           ├── testImageEval.cpp       # 直方图 / PSNR
│           ├── testImageMetadata.cpp   # EXIF / GPS
│           ├── testJobUtils.cpp        # 输出路径与重命名模板
│           ├── testHdr2SdrSource.cpp / testHdr2SdrToneMap.cpp
│           ├── testHeif10.cpp / testSdr2Hdr.cpp
│           ├── testPerfStat.cpp        # 性能统计 / Perfetto trace
│           ├── testTransferFunc.cpp    # sRGB / PQ / HLG 传递函数
│           └── GPU 专用（当前不编译）：testAnime4K.cpp、testGlHdr2Sdr.cpp
│
├── ThirdParty/                     # 第三方子模块
│   ├── glad/                       # glad2（UI 现用 ImGui 自带 OpenGL3 loader）
│   └── glfw/                       # GLFW 窗口/上下文管理
│
└── resource/                       # 测试资源
    ├── testImage/                  # 测试用图片
    ├── outImage/                   # 输出目录
    └── res/                        # 应用资源与截图
```

---

## 第三方依赖

| 库 | 版本 | 用途 | 许可 | 商业使用 |
|----|------|------|------|----------|
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.92.8 WIP | GUI 框架 | MIT | 允许 |
| [GLAD2](https://github.com/Dav1dde/glad) | 0.1.36 | OpenGL 函数加载（保留子模块，UI 已改用 ImGui 自带加载器） | MIT | 允许 |
| [GLFW](https://github.com/glfw/glfw) | 3.4 | 窗口与 OpenGL 上下文管理 | Zlib | 允许 |
| [Eigen](https://eigen.tuxfamily.org/) | 3.x | 线性代数 / 矩阵运算 | MPL-2.0 | 允许（修改文件需公开） |
| [stb](https://github.com/nothings/stb) | v2.30（子模块） | PNG/JPEG/BMP/HDR 编解码 | MIT / Public Domain | 允许 |
| [TinyTIFF](https://github.com/jkriege2/TinyTIFF) | 4.0.1 | TIFF 读写 | LGPL-3.0 | 允许（静态链接需可重链接） |
| [libwebp](https://github.com/webmproject/libwebp) | v1.6.0 | WebP 编解码 | BSD-3-Clause | 允许 |
| [libheif](https://github.com/strukturag/libheif) | v1.23.0 | HEIF/AVIF 编解码 | LGPL-3.0 | 允许（静态链接需可重链接） |
| [libde265](https://github.com/strukturag/libde265) | v0.1-2549 | HEVC 解码（libheif 依赖） | LGPL-3.0 | 允许（静态链接需可重链接） |
| [aom](https://aomedia.googlesource.com/aom) | latest | AV1 编解码（libheif 依赖） | BSD-2-Clause + PATENTS | 允许 |
| [giflib](https://giflib.sourceforge.net/) | latest | GIF 读写 | MIT | 允许 |
| [LibRaw](https://github.com/LibRaw/LibRaw) | 0.22.0 | Camera RAW 解码 | LGPL-2.1 / CDDL-1.0 | 允许（LGPL 需可重链接） |
| [nanosvg](https://github.com/memononen/nanosvg) | latest | SVG 解析与栅格化 | Zlib | 允许 |
| [Tiny JPEG Encoder](https://github.com/serge-rgb/TinyJPEG) | latest | JPEG 编码 | Public Domain | 允许 |
| [Anime4K](https://github.com/bloc97/Anime4K) | latest | 超分/修复/去模糊着色器（imagegl-plugin 内） | MIT | 允许 |
| [Google Test](https://github.com/google/googletest) | v1.18.0（子模块） | 单元测试框架 | BSD-3-Clause | 允许（仅测试） |
| [imageinfo](https://github.com/xiaozhuai/imageinfo) | latest | 图像格式探测 | MIT | 允许 |
| [dirent](https://github.com/tronkko/dirent) | latest | 目录遍历 | MIT | 允许 |

> 上述组件均允许商业使用。分发二进制时须保留版权与许可声明，并履行 LGPL / MPL 等相应义务；完整清单、版本与合规操作见 [第三方许可证与商业使用说明](doc/licenses.md)。imagegl 插件及其许可证由插件仓库单独发布，不随本仓库绿色包分发。

---

## 编译指南

基于 CMake 构建，支持 Windows（MSVC / MinGW）、Linux（x64）与 Linux aarch64 交叉编译。常用目标：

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

Windows MSVC 构建使用静态 CRT，绿色包不依赖 `VCRUNTIME140.dll`、`MSVCP140.dll` 或 VC++ Redistributable。构建目标列表、工具链要求、各平台命令、可选功能、测试与打包见 [编译指南](doc/build-guide.md)。Linux 包也可在 WSL 2 中构建，步骤见 [WSL 构建 Linux 版本](doc/build-guide.md#wsl-构建-linux-版本)。

CI 与发布：`.github/workflows/ci.yml` 在 push/PR 上执行 Windows MSVC x64 与 Linux GCC x64 的 configure/build/ctest；`.github/workflows/release.yml` 在推送 `vX.Y.Z` 标签时校验标签与 `app/version.h` 一致，并打包绿色包。

---

## 使用说明

- GUI：各模式、菜单、快捷键与插件状态见 [ImageViewer GUI 功能说明](doc/imageviewer-app-manual.md)，特色能力与典型场景见 [ImageViewer 特色功能说明](doc/imageviewer-features.md)。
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