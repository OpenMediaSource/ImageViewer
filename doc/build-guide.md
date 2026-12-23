# ImageViewer 编译指南

面向参与 ImageViewer 开发的工程师，说明工具链准备、构建目标、日常编译、测试和发布打包。除特别说明外，所有命令均从仓库根目录执行。

> 日常开发无需完整阅读本文：先完成[快速开始](#快速开始)，需要定位产物或选择目标时再看[构建目标](#构建目标)。

---

## 目录

- [快速开始](#快速开始)
- [构建目标](#构建目标)
- [前置要求](#前置要求)
- [构建系统概览](#构建系统概览)
- [Windows 编译](#windows-编译)
- [Linux 编译](#linux-编译)
- [macOS 编译](#macos-编译)
- [WSL 构建 Linux 版本](#wsl-构建-linux-版本)
- [可选功能](#可选功能)
- [单元测试](#单元测试)
- [绿色包打包](#绿色包打包)
- [常见问题](#常见问题)

---

## 快速开始

```bash
# 1. 获取源码与子模块
git submodule update --init --recursive

# 2. 配置（Windows + Visual Studio 2022 示例）
cmake -S . -B build -G "Visual Studio 17 2022" -A x64

# 3. 只构建 GUI 及其依赖
cmake --build build --config Debug --target ImageViewApp --parallel 8

# 4. 构建并运行测试
cmake --build build --config Debug --target ImageViewTest --parallel 8
ctest --test-dir build -C Debug --output-on-failure
```

Windows 下产物为 `build/ImageViewApp/Debug/ImageViewApp.exe`。其他平台与工具链见 [Windows 编译](#windows-编译)、[Linux 编译](#linux-编译) 和 [WSL 构建 Linux 版本](#wsl-构建-linux-版本)。

---

## 构建目标

### 路径约定

下表以 MSVC 多配置生成器为例：

- `<config>` 为 `Debug`、`Release` 等构建配置。
- MinGW Makefiles、Ninja、Unix Makefiles 等单配置生成器没有 `<config>/` 层级；Linux 可执行文件无 `.exe` 后缀，MinGW 仍为 `.exe`。
- 所有路径均相对于仓库根目录。

### 业务目标

| 目标 | 类型 | 用途 | 典型产物 |
|------|------|------|----------|
| `ImageViewApp` | 可执行文件 | GUI 图像查看器，日常开发的主要目标 | `build/ImageViewApp/<config>/ImageViewApp.exe` |
| `ivplugin-host` | 可执行文件 | 进程外插件沙箱宿主（来自 `plugins/ivplugin-host` 子模块），随绿色包分发 | `build/ImageViewApp/<config>/ivplugin-host.exe` |
| `ImageView` | 静态库 | CPU 图像处理核心库（含 `ImageIO` 目标文件），供 App、CLI 与测试链接 | `build/ImageViewLib/<config>/ImageView.lib` |
| `formattrans` | 可执行文件 | 命令行格式转换工具 | `build/ImageViewUtils/<config>/formattrans.exe` |
| `scale` | 可执行文件 | 命令行缩放工具 | `build/ImageViewUtils/<config>/scale.exe` |
| `rotate` | 可执行文件 | 命令行旋转工具 | `build/ImageViewUtils/<config>/rotate.exe` |
| `imgproc` | 可执行文件 | 格式转换、旋转、缩放一站式工具 | `build/ImageViewUtils/<config>/imgproc.exe` |
| `ImageViewTest` | 可执行文件 | Google Test 单元测试集 | `build/ImageViewTest/UnitTest/<config>/ImageViewTest.exe` |
| `package_ImageViewApp_portable` | 自定义目标 | 生成绿色包，自动构建 App、四个 CLI 工具与 `ivplugin-host` | `build/dist/ImageViewer-*-portable.*` |

单配置生成器的产物示例：

```text
build/ImageViewLib/libImageView.a
build/ImageViewApp/ImageViewApp.exe        # MinGW
build/ImageViewApp/ImageViewApp            # Linux
build/ImageViewUtils/formattrans.exe       # MinGW
build/ImageViewTest/UnitTest/ImageViewTest
```

### 内部与第三方目标

以下目标通常由上层目标自动拉起，**日常开发不要直接指定**：

| 目标 | 类型 | 说明 |
|------|------|------|
| `ImageIO` | OBJECT 库 | 图像编解码实现，目标文件直接编入 `ImageView` |
| `imageplugin_runtime` | 静态库 | 进程外插件客户端/宿主协议实现（来自 `plugins/ivplugin-client` 子模块），供 `ImageViewApp` 与 `ivplugin-bench` 链接 |
| `imgui` | OBJECT 库 | Dear ImGui 源码，目标文件直接编入 `ImageViewApp` |
| `glfw` | 静态库 | 窗口与 OpenGL 上下文 |
| `glad` | 静态库 | OpenGL 函数加载（保留子模块；UI 实际使用 ImGui 自带 loader） |
| `ivplugin-bench` | 可执行文件 | 插件传输性能诊断工具，`EXCLUDE_FROM_ALL`，需显式构建 |
| `raw` | 静态库 | 内置 LibRaw |
| `gtest`、`gtest_main` | 静态库 | Google Test，仅测试使用 |
| `webp`、`heif` | INTERFACE 库 | 转发第三方库的头文件、编译定义和构建顺序 |
| `tinytiff` | 内联静态库 | 直接编译 TinyTIFF 源码，携带头文件目录与静态宏 |
| `webp_build`、`heif_build`、`de265_build`、`aom_build` | ExternalProject | 两阶段静态构建，一般无需手动构建 |

> Makefile / Ninja 生成器可用 `cmake --build build --target help` 查看全部目标；Visual Studio 生成器请在解决方案资源管理器中查看。

### 按场景选择目标

| 场景 | 建议命令 |
|------|----------|
| 只改 GUI | `cmake --build build --config Debug --target ImageViewApp` |
| 改核心库或 CLI | `cmake --build build --config Debug --target ImageViewApp formattrans scale rotate imgproc` |
| 跑单元测试 | `cmake --build build --config Debug --target ImageViewTest` |
| 出发布包 | `cmake --build build --config Release --target package_ImageViewApp_portable` |
| 全量构建 | 省略 `--target`，构建当前生成器的全部默认目标 |

---

## 前置要求

| 项目 | 要求 |
|------|------|
| CMake | ≥ 3.16；完整功能建议 3.16.3+（低于 3.16.3 时 libheif 集成会自动禁用） |
| C++ 标准 | 主体 C++17；libheif 需要 C++20 |
| Git | 需要拉取子模块 |
| Windows | Visual Studio 2022（含“使用 C++ 的桌面开发”），或 MinGW-w64 GCC ≥ 8；MSVC 构建使用静态 CRT，无需安装 VC++ Redistributable |
| Linux | GCC ≥ 10 或 Clang ≥ 12；X11 与 OpenGL 开发库 |
| macOS | Xcode Command Line Tools（AppleClang）；OpenGL 框架随系统提供；建议 macOS 11+（arm64 的部署目标下限） |
| 可选工具 | NASM/YASM 与 Perl，用于 aom 的 x86_64 SIMD 构建；缺失时退化为 generic |

说明：

- 只使用基础功能时，可通过 `-DWITH_LIBHEIF=OFF` 跳过 C++20 要求，此时 GCC 8/9 也可构建。
- Windows 的 OpenGL 库随 Visual Studio/Windows SDK 提供，无需额外安装。
- MSVC 构建默认静态链接 C/C++ 运行库（Release `/MT`、Debug `/MTd`），因此 x64 与 ARM64 绿色包都不需要 `VCRUNTIME140.dll`、`MSVCP140.dll` 或 VC++ Redistributable。
- Linux 和 WSL 的依赖安装命令见[Linux 编译](#linux-编译)。

### 子模块同步

```bash
git submodule update --init --recursive
```

HEIF/AVIF（libheif、libde265、aom）、Camera RAW（LibRaw）、WebP（libwebp）、TIFF（TinyTIFF）等子模块未初始化时，对应功能会在配置阶段自动禁用。

---

## 构建系统概览

### 目录结构

```text
ImageViewer/
├── CMakeLists.txt          # 顶层配置与子项目入口
├── cmake/                  # 构建配置、打包、交叉编译工具链
├── ImageViewLib/           # 核心静态库 ImageView（含 ImageIO；GPU 模块已迁至 imagegl-plugin）
├── ImageViewApp/           # GUI 程序 ImageViewApp（插件两端来自 plugins/ 下的子模块）
├── ImageViewUtils/         # 命令行工具
└── ImageViewTest/          # Google Test 单元测试
```

### 依赖关系

```text
ImageViewApp ──> ImageView ──> ImageIO ──> 第三方库
ImageViewApp ──> imageplugin_runtime ──> image-plugin-sdk
ivplugin-host ─> image-plugin-sdk          # 沙箱只依赖契约，不依赖运行时
ivplugin-bench ─> imageplugin_runtime       # 诊断工具，才需要运行时
ImageViewTest ─> ImageView + gtest
formattrans / scale / rotate / imgproc ──> ImageView
```

### 构建要点

- **默认构建类型**：单配置生成器未指定 `CMAKE_BUILD_TYPE` 时自动使用 `Release`，避免 `$<CONFIG>` 为空导致第三方静态库路径解析失败。
- **多配置生成器**：Visual Studio 使用 `--config Debug|Release` 明确选择配置，同一构建目录可容纳多个配置。
- **构建目录隔离**：不同生成器、目标架构使用独立目录，例如 `build`、`build-mingw`、`build-arm64`、`build-linux-arm64`；单配置生成器的不同构建类型也建议分开。
- **源文件收集**：App、核心库与插件运行时使用 `CONFIGURE_DEPENDS` glob；CLI 和测试使用 `aux_source_directory`，**新增 CLI/测试源文件后需重新执行一次 configure**。
- **C++ 标准**：工程主体为 C++17；libheif 单独以 C++20 构建，不会提高主工程的 C++ 标准。
- **静态库**：`ImageView` 为源码级静态库，没有跨模块导出宏。
- **插件**：GPU 算子在 imagegl-plugin 仓库；插件的沙箱与客户端分别在 `plugins/ivplugin-host`、`plugins/ivplugin-client` 子模块，本仓库只接入与打包。插件运行时按 app 的日志落地编译（`IVPLUGIN_USE_EXTERNAL_LOG` → `log.h`），所以本仓库里的 `ivplugin-bench` 也连带链接 `ImageView` 以取到同一套日志符号；在 `ivplugin-host` 仓库里单独构建时没有这个依赖，日志走 stderr。本地自测可用 `-DIMAGEVIEWER_PLUGIN_DLL=... -DIMAGEVIEWER_PLUGIN_LICENSE=...` 把插件暂存到 `<app>/plugins/imagegl/`（macOS 为 `ImageViewer.app` 同级的 `plugins/imagegl/`，库名为 `libimagegl_plugin.dylib`），打包时会删除并校验。

### 第三方库集成

| 库 | 集成方式 | 说明 |
|----|----------|------|
| libwebp | ExternalProject 两阶段静态构建 | MinGW 下自动关闭 SIMD |
| libheif / libde265 / aom | ExternalProject 两阶段静态构建 | libheif 需 C++20；aom 缺少汇编器时退化为 generic |
| LibRaw | 内联静态库 | 子模块无 CMakeLists，由 `ImageViewLib/io/CMakeLists.txt` 直接编译 |
| giflib | 直接编译源码 | 剔除工具程序与 MSVC 不兼容的源文件 |
| TinyTIFF | 内联静态库 | 直接编译子模块源码，不依赖其 CMake（兼容 CMake 3.16） |
| stb / nanosvg / Eigen | 源码或头文件引入 | 无需独立构建 |
| Dear ImGui / GLFW / GLAD | 源码引入 | ImGui 以 OBJECT 库编入 App |
| Google Test | 子模块独立构建 | 仅构建 gtest，关闭 gmock 与安装规则 |

许可证与静态链接义务见[许可证与商业使用说明](licenses.md)。

---

## Windows 编译

### Visual Studio 2022（x64）

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug --target ImageViewApp --parallel 8
```

运行：`build/ImageViewApp/Debug/ImageViewApp.exe`。

### MSVC 运行库

Windows 的 MSVC 构建统一使用静态 CRT：

- Release / RelWithDebInfo / MinSizeRel：`/MT`
- Debug：`/MTd`
- 顶层工程、`ImageView`、四个 CLI、测试，以及 libwebp、libde265、aom、libheif 等 ExternalProject 使用同一设置（内联编译的 TinyTIFF 同样使用静态 CRT）。
- 绿色包因此不包含 `VCRUNTIME140*.dll`、`MSVCP140*.dll`、`ucrtbase.dll`，目标机也无需安装 VC++ Redistributable。

如果构建目录是在旧版 `/MD` 配置下生成的，请删除后重新 configure，避免 CRT 不一致导致 `LNK2038` 或仍然依赖运行库 DLL：

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
```

### MinGW-w64

MinGW 使用单配置生成器，默认 `Release`：

```bash
cmake -S . -B build-mingw -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw --target ImageViewApp --parallel 8
```

运行：`build-mingw/ImageViewApp/ImageViewApp.exe`。

MinGW 构建会自动静态链接 `libgcc`、`libstdc++` 与 `winpthread`，绿色包无需附带对应 DLL。

### Windows on ARM64

使用独立的构建目录和 `-A ARM64`：

```bash
cmake -S . -B build-arm64 -G "Visual Studio 17 2022" -A ARM64
cmake --build build-arm64 --config Release --target ImageViewApp --parallel 8
```

便携包名称为 `ImageViewer-<版本>-win-arm64-portable.zip`（版本号取自 `ImageViewApp/app/version.h`）。运行验证需在 ARM64 设备或 Windows on ARM 模拟器上进行。

ARM64 构建同样使用静态 CRT，无需额外复制 ARM64 版 VC++ 运行库。不要从 `VC\Tools\MSVC\...\bin\Hostx64\arm64` 复制同名 DLL；该目录包含的是 x64 主机工具，不是 ARM64 运行库。

---

## Linux 编译

### 安装依赖

```bash
sudo apt update
sudo apt install -y build-essential cmake git python3 nasm perl \
  xorg-dev libgl1-mesa-dev
```

- `nasm` / `perl`：aom 在 x86_64 上生成 SIMD 代码时需要；缺失时仍可构建，但性能下降。
- `xorg-dev` / `libgl1-mesa-dev`：GLFW 与 OpenGL 的头文件和链接库。

### 本机构建

```bash
cmake -S . -B build-linux -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux --parallel "$(nproc)"
```

常用目标：

```bash
cmake --build build-linux --target ImageViewApp
cmake --build build-linux --target ImageViewTest
ctest --test-dir build-linux --output-on-failure
```

### Linux aarch64（x64 主机交叉编译）

1. 启用 multiarch 并安装 arm64 工具链与依赖：

```bash
sudo dpkg --add-architecture arm64
# 按发行版要求配置 amd64 与 arm64 软件源后执行：
sudo apt update
sudo apt install -y gcc-aarch64-linux-gnu g++-aarch64-linux-gnu \
  libx11-dev:arm64 libxrandr-dev:arm64 libxinerama-dev:arm64 \
  libxcursor-dev:arm64 libxi-dev:arm64 libgl1-mesa-dev:arm64
```

2. 使用独立构建目录交叉编译：

```bash
cmake -S . -B build-linux-arm64 -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake
cmake --build build-linux-arm64 --parallel "$(nproc)"
```

产物自动使用 `linux-arm64` 命名。

---

## macOS 编译

### 安装依赖

```bash
xcode-select --install    # AppleClang、codesign 与 SDK
```

CMake 3.16+ 与 Ninja 可通过 Homebrew 安装（`brew install cmake ninja`）。OpenGL 头文件与框架随系统 SDK 提供，GLFW 走 Cocoa 后端，不需要 X11 依赖。

### 本机构建

```bash
cmake -S . -B build-macos -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-macos --parallel
```

产物是标准 `.app` bundle（可执行文件名 `ImageViewer`）：

```text
build-macos/ImageViewApp/ImageViewer.app/Contents/MacOS/ImageViewer
build-macos/ImageViewApp/ivplugin-host     # 构建目录内的沙箱，构建后会暂存进 bundle
```

运行：

```bash
open build-macos/ImageViewApp/ImageViewer.app
# 或在终端直接运行以查看日志：
build-macos/ImageViewApp/ImageViewer.app/Contents/MacOS/ImageViewer
```

要点：

- 构建期会把 `res/*.lang` 与 `ivplugin-host` 暂存进 bundle：语言文件进 `Contents/Resources`，沙箱进 `Contents/MacOS`，因此从 Finder 启动也能正确加载。
- 配置（`appConfig.txt`、`imgui.ini`）写入 `~/Library/Application Support/ImageViewer/`，不再依赖进程工作目录（Finder 启动时 CWD 为 `/`）。
- 默认部署目标为 `CMAKE_OSX_DEPLOYMENT_TARGET=11.0`，可在命令行覆盖。
- 第三方库（libwebp / libheif / aom 等）以静态库构建，架构、部署目标与 sysroot 通过 `EP_APPLE_ARGS` 透传给它们的 ExternalProject 子构建。

### 架构（单架构构建）

macOS 只支持单架构：arm64 与 x86_64 分别构建，不支持 Universal。Intel 机器或需要 x64 包时：

```bash
cmake -S . -B build-macos-x64 -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_OSX_ARCHITECTURES=x86_64
cmake --build build-macos-x64 --parallel
```

在 Apple Silicon 上构建通用（arm64+x86_64）会直接被 CMake 拒绝。

### 单元测试

```bash
cmake --build build-macos --target ImageViewTest --parallel
ctest --test-dir build-macos --output-on-failure
```

CI 的 macOS runner 没有可用 GL 上下文；GPU 相关测试已随 imagegl-plugin 迁出本仓库。

---

## WSL 构建 Linux 版本

WSL 2 直接使用 Ubuntu 工具链构建 Linux 包，适合本地调试和快速迭代；Windows 11 的 WSLg 可直接运行 GUI。

### 安装 WSL 与依赖

```powershell
wsl --install -d Ubuntu-24.04
wsl --set-default-version 2
wsl -l -v
```

进入 Ubuntu 后安装依赖，命令与[Linux 编译](#linux-编译)相同：

```bash
sudo apt update
sudo apt install -y build-essential cmake git python3 nasm perl \
  xorg-dev libgl1-mesa-dev
```

### 获取源码

建议把仓库放在 WSL 原生文件系统，不要直接使用 `/mnt/c`、`/mnt/d`：

```bash
mkdir -p ~/src && cd ~/src
git clone --recurse-submodules <仓库地址> ImageViewer
cd ImageViewer
```

已有 Windows 源码时可复制到 WSL：

```bash
mkdir -p ~/src
rsync -a --exclude build --exclude 'build-*' --exclude out \
  /mnt/d/VScode/sourcecode/ImageViewer/ ~/src/ImageViewer/
```

### 构建、测试与打包

```bash
cd ~/src/ImageViewer
cmake -S . -B build-linux -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux --parallel "$(nproc)"
ctest --test-dir build-linux --output-on-failure
cmake --build build-linux --target package_ImageViewApp_portable
```

产物：

```text
~/src/ImageViewer/build-linux/dist/ImageViewer-<版本>-linux-x64-portable.tar.gz
```

aarch64 交叉编译先在 WSL 中完成 [Linux aarch64](#linux-aarch64x64-主机交叉编译) 的依赖安装，再将构建目录换成 `build-linux-arm64` 并传入同一工具链文件。

需要完整 GUI 验证时，在 Windows 11 + WSLg 下运行：

```bash
./build-linux/ImageViewApp/ImageViewApp
```

注意事项：

- 不要复用 Windows 的 `build/`，生成器、路径分隔符和缓存均不兼容。
- x64 与 aarch64 构建目录必须分开。
- 首次完整构建会编译 libheif、aom、libwebp、LibRaw 等组件，内存不足时降低并行度，或关闭可选功能。
- 在 Windows 中访问产物：`\\wsl$\Ubuntu-24.04\home\<用户名>\src\ImageViewer\build-linux\dist`。

---

## 可选功能

所有选项默认开启；子模块缺失或编译器不满足要求时自动禁用。

| 功能 | CMake 选项 | 默认值 | 依赖 | 说明 |
|------|------------|--------|------|------|
| GIF 支持 | `WITH_GIFLIB` | ON | giflib 子模块 | GIF87a/89a 多帧读写 |
| WebP 支持 | `WITH_LIBWEBP` | ON | libwebp 子模块 | WebP 编解码 |
| HEIF/AVIF 支持 | `WITH_LIBHEIF` | ON | libheif、libde265、aom | 需 C++20；耗时最长的可选组件 |
| Camera RAW 支持 | `WITH_LIBRAW` | ON | LibRaw 子模块 | `.cr2`、`.nef`、`.arw`、`.dng` 等 |

精简构建（关闭可选编解码器，适合快速迭代）：

```bash
cmake -S . -B build-lite -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release \
      -DWITH_GIFLIB=OFF -DWITH_LIBWEBP=OFF -DWITH_LIBHEIF=OFF -DWITH_LIBRAW=OFF
cmake --build build-lite --target ImageViewApp --parallel 8
```

只关闭 HEIF/AVIF（通常可显著缩短首次完整构建时间）：

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release \
      -DWITH_LIBHEIF=OFF
```

---

## 单元测试

测试目标与 CTest 项：

```bash
cmake --build build --config Debug --target ImageViewTest --parallel 8
ctest --test-dir build -C Debug --output-on-failure
```

常用过滤：

```bash
# 只跑 BT.709 YUV 矩阵套件
ctest --test-dir build -C Debug -R ImageViewTestYuvMatrixBt709 --output-on-failure

# 查看详细命令与输出
ctest --test-dir build -C Debug -V

# 列出测试项
ctest --test-dir build -C Debug -N
```

GPU 用例默认跳过，需要时设置：

```bash
IMAGEVIEW_RUN_GPU_TESTS=1 ctest --test-dir build -C Debug --output-on-failure
```

测试目录、CTest 项、过滤方式与覆盖范围见 [ImageViewTest 单元测试说明](imageviewtest-guide.md)。

---

## 绿色包打包

`package_ImageViewApp_portable` 会构建并收集：

- `ImageViewApp`（macOS 为整个 `ImageViewer.app` bundle）
- `formattrans`、`scale`、`rotate`、`imgproc`
- `ivplugin-host`（插件沙箱宿主进程，与 app 协议版本必须一致；macOS 上位于 bundle 的 `Contents/MacOS`）
- `ImageViewApp/res/*.lang`（macOS 上位于 bundle 的 `Contents/Resources`）
- 自动解析的非系统运行时依赖（MSVC 静态 CRT 构建下通常没有额外 DLL；Linux 仍会收集需要的非系统库）

不包含 `ImageViewTest`。Windows 打包脚本会检查包内是否混入 `MSVCP140`、`VCRUNTIME140`、`ucrtbase` 等运行库 DLL，发现时直接报错。

**绿色包不包含插件及其许可证**：`imagegl_plugin.dll`、`imagegl_plugin.lic` 与插件清单由 `imagegl-plugin` 仓库独立发布，与本包互不干涉。打包脚本不复制 `<app>/plugins`，并会清理复用构建目录时残留的 `plugins/` 与 `*.lic`；若包里仍检出这两类内容会直接 `FATAL_ERROR`。开发期用 `-DIMAGEVIEWER_PLUGIN_DLL` / `-DIMAGEVIEWER_PLUGIN_LICENSE` 暂存到构建输出目录仅供本地自测，不影响发布包。macOS 的本地暂存位于 `.app` 同级 `plugins/imagegl/`（不修改 bundle 签名），发布包同样不带这些文件；macOS 插件包内的 `.dylib` 由插件仓库做 ad-hoc 签名，ImageViewer 自身的 bundle 与 CLI 也使用 ad-hoc 签名。

### Windows

```bash
cmake --build build --config Release --target package_ImageViewApp_portable --parallel 8
```

输出：

```text
build/dist/ImageViewer-<版本>-win64-portable.zip
build/dist/ImageViewer-<版本>-win-arm64-portable.zip    # -A ARM64
```

### Linux

```bash
cmake --build build-linux --target package_ImageViewApp_portable --parallel "$(nproc)"
```

输出：

```text
build-linux/dist/ImageViewer-<版本>-linux-x64-portable.tar.gz
build-linux-arm64/dist/ImageViewer-<版本>-linux-arm64-portable.tar.gz
```

> 绿色包不包含 `/lib`、`/usr/lib` 下的系统库；目标机仍需具备 `libgl1`、`libx11-6`、`libxrandr2`、`libxinerama1`、`libxcursor1`、`libxi6` 等运行库。

### macOS

```bash
cmake --build build-macos --target package_ImageViewApp_portable --parallel
```

输出：

```text
build-macos/dist/ImageViewer-<版本>-macos-arm64-portable.zip   # Apple Silicon
build-macos/dist/ImageViewer-<版本>-macos-x64-portable.zip     # Intel / x86_64
```

压缩包根目录包含 `ImageViewer.app` 与四个 CLI 工具（`ivplugin-host` 在 bundle 内）。由于没有 Developer ID，打包脚本用 `codesign --force --deep --sign -` 做 **ad-hoc 签名**（bundle 与每个 CLI 可执行文件），发布流水线会用 `codesign --verify --deep --strict` 复核；这不会通过公证，用户首次打开可能看到“无法验证开发者”，可用右键“打开”放行，或：

```bash
xattr -dr com.apple.quarantine /Applications/ImageViewer.app
```

### 版本号与发布流程

`ImageViewApp/app/version.h` 是版本号的**唯一来源**。顶层 `CMakeLists.txt` 解析其中的
`IMAGEVIEWER_VERSION_MAJOR/MINOR/PATCH` 并传给 `project(... VERSION ...)`，以下三处因此
不会各自漂移：

- 产物名：`ImageViewer-<版本>-win64-portable.zip`、`ImageViewer-<版本>-win-arm64-portable.zip`、`ImageViewer-<版本>-linux-x64-portable.tar.gz`、`ImageViewer-<版本>-linux-arm64-portable.tar.gz`、`ImageViewer-<版本>-macos-arm64-portable.zip`、`ImageViewer-<版本>-macos-x64-portable.zip`；
- 程序内：窗口标题与“关于”窗口显示版本 + 短 commit（CMake 注入 `IMAGEVIEWER_GIT_COMMIT`）；
- 标签：`.github/workflows/release.yml` 先校验 tag `vX.Y.Z` 与 `version.h` 一致，再打包发布。

发版步骤：

1. 修改 `ImageViewApp/app/version.h` 中的三个数字；
2. 提交，并在该提交上打 tag：`git tag vX.Y.Z && git push origin vX.Y.Z`；
3. CI 构建六种平台/架构绿色包，附 `SHA256SUMS.txt` 生成 draft Release，人工补发行说明后发布。

### 持续集成

- `.github/workflows/ci.yml`：push / PR 门禁，Windows MSVC x64、Linux GCC x64 与 macOS AppleClang arm64 各自执行 configure、build 与 `ctest`；`v*` 标签由发布流水线接管。
- `.github/workflows/release.yml`：`v*` 标签触发，先校验标签与 `version.h` 一致，再打包 Windows x64/ARM64、Linux x64/ARM64（Docker）与 macOS arm64/x64 六种绿色包。
- 两条流水线都依赖子模块；修改 `.gitmodules` 或新增子模块时要同步更新 CI。

### Gitee 镜像发版

国内镜像仓 <https://gitee.com/OpenMedia/ImageViewer> 的**代码**由 Gitee「仓库镜像管理」从
GitHub 拉取（只同步分支、标签、提交，最短触发间隔 5 分钟）；**发行版与二进制包**镜像功能
带不过来，由 `.github/workflows/release-gitee.yml` 在 GitHub Release **正式发布后**通过
Gitee OpenAPI 推送。

之所以挂在 `release: published` 而不是打 tag 的那一刻：`release.yml` 产出的是 draft，
维护者补完发行说明点发布才对外；如果在 draft 阶段就推 Gitee，国内镜像会早于 GitHub 上线。

流程：

1. `release.yml` 构建六种平台包与 `SHA256SUMS.txt`，生成 draft Release；
2. 人工补发行说明并 **Publish release**；
3. `release-gitee.yml` 触发：运行同步脚本单元测试，`gh release download` 取回 7 个附件，
   核对齐全后用 `sha256sum -c SHA256SUMS.txt` 验证下载包，再调同步脚本。

同步脚本 `.github/scripts/sync_gitee_release.py` 只用标准库实现，GitHub Actions 与本地/
云主机都能直接跑：

| 步骤 | 行为 |
|------|------|
| 建 tag | 先等待 Gitee 镜像同步 tag（默认最多 300s）；仍未见时用 GitHub tag 指向的 commit 作 `target_commitish` 直接建发行版，必要时补建 tag |
| 建发行版 | `GET /releases/tags/{tag}` 命中即复用，否则创建；正文 = GitHub 原文 + 固定尾注（附件说明、历史版本链接、“以 GitHub 为准”） |
| 容量预留 | 上传前按“现有附件 + 本次预计附件”核算，超出 `--max-bytes`（默认 1 GB）时从最旧的非当前版本开始删除二进制腾空间；仍超限则上传前失败 |
| 传附件 | 顺序逐个上传（Gitee 会限流），同名且 size 一致直接跳过，size 不符先 `DELETE` 再传；单文件失败退避重试 3 次（5/15/45s），超时按 900s 计 |
| 校验 | 上传后重新列附件，核对数量与 size，任一不符即失败，避免留下残缺包 |
| 归档 | 上传后按版本号保留最近 `--keep` 个版本的二进制，始终保护当前同步/回填的发行版；更老的删掉 `*.zip` / `*.tar.gz`，保留发行版本身并在正文追加“二进制请到 GitHub Releases 下载”。若保留版本仍超出容量预算，继续删除最旧的非当前版本 |
| 并发 | workflow 使用全局 `gitee-mirror` 并发组，不同 tag 的回填/重试也串行，避免两次裁剪互相删错附件 |

一次性配置：

1. Gitee → 设置 → 私人令牌，勾选 `projects`（读写），令牌只在 GitHub 侧保存，不要提交进仓库；
2. GitHub 仓库 → Settings → Secrets and variables → Actions，新增 secret `GITEE_TOKEN`；
3. 可选：新增 variable `GITEE_KEEP`（默认 `5`）覆盖保留版本数。

手工补跑与回填历史版本：

```bash
# 方式一：GitHub Actions → Gitee Mirror → Run workflow，填 tag（如 v1.1.0）
# 方式二：先跑脚本单元测试，再本地看计划（不写 Gitee）后真正同步；脚本幂等，可反复重跑
python3 -m unittest discover -s .github/scripts -p 'test_*.py' -v
GITEE_TOKEN=xxx python .github/scripts/sync_gitee_release.py --tag v1.1.0 --keep 5 --dry-run
GITEE_TOKEN=xxx python .github/scripts/sync_gitee_release.py --tag v1.1.0 --keep 5
```

容量与保留：Gitee 单个附件上限 100M、单仓附件总量上限 1G（推荐项目 5G；上限调整时可用
`--max-bytes` 覆盖脚本默认的 1,000,000,000 字节预算）。当前一版 7 个文件约 **143.3MiB
（150.3MB）**；Gitee 已有两版旧包约 **267.8MiB（280.8MB）**。`keep=5` 下到 `v1.4.0` 上传
完成、裁剪前峰值约 **841MiB（882MB）**，低于 1G；裁剪掉两版旧包后稳定保留 5 版约
**717MiB（751MB）**。单版长期超过约 200MB 时 5 版会触顶，脚本会先按容量预算清理，再按
`keep` 归档；当前同步版本始终不会被删除，单版自身超过预算则上传前直接失败。再增长时把
二进制拆到独立仓或对象存储，主仓始终以 GitHub 为准。

---

## 常见问题

**Q: 切换分支或移动源文件后，构建提示找不到旧的 `.cpp`？**

CMake 生成的工程仍引用旧路径。重新执行 configure 更新生成文件，必要时删除对应构建目录后重建：

```bash
cmake -S . -B build
```

**Q: 配置或链接时报找不到 `.../Release/lib/libwebp.a`？**

单配置生成器必须保持构建类型一致。不要在同一构建目录中混用 Debug/Release 缓存；建议分别使用 `build` 与 `build-release`。

**Q: 启动时提示缺少 `VCRUNTIME140.dll` 或 `MSVCP140.dll`？**

正常构建不应出现这些依赖。先用 `dumpbin /dependents` 检查产物；若仍出现，通常是从旧 `/MD` 构建目录增量构建导致。删除对应构建目录后重新 configure/build，并确认 `ImageViewApp.vcxproj` 中 Debug/Release 的 `RuntimeLibrary` 分别为 `MultiThreadedDebug` / `MultiThreaded`。ExternalProject 子目录（`build-*/ImageViewLib/io/*-build`）也应重新生成。

**Q: HEIF/AVIF 始终被禁用？**

确认 libheif 子模块已初始化，并使用 GCC ≥ 10、Clang ≥ 12 或 MSVC ≥ 19.28（VS 2019 16.11+）。同时检查 CMake 是否为 3.16.3+。

**Q: 交叉编译或 ARM64 构建出现缓存冲突？**

不同架构必须使用独立构建目录，例如 `build`、`build-arm64`、`build-linux-arm64`。不要复制或复用其他架构的 CMake 缓存。

**Q: 新增 CLI 或测试源文件后没有参与编译？**

`ImageViewUtils` 和 `ImageViewTest` 使用 `aux_source_directory`，新增源文件后需重新执行一次 `cmake -S . -B build`。

**Q: macOS 上第一次打开应用提示“无法验证开发者”或“已损坏”？**

发布包只有 ad-hoc 签名、没有公证。用右键 →“打开”放行，或去掉隔离属性：

```bash
xattr -dr com.apple.quarantine /Applications/ImageViewer.app
```

---

## 相关文档

- [ImageViewer 项目说明](imageviewer-overview.md)
- [ImageViewTest 单元测试说明](imageviewtest-guide.md)
- [ImageViewUtils 命令行工具使用说明](imageviewutils-guide.md)
- [许可证与商业使用说明](licenses.md)
- [Docker 构建 Linux 版本](../docker/README.md)
