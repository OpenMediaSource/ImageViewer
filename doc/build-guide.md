# ImageViewer 编译指南

本文档介绍 ImageViewer 项目的编译流程，涵盖构建系统结构、各平台编译步骤、可选功能开关、单元测试与绿色包打包。

---

## 目录

- [构建系统概览](#构建系统概览)
- [前置要求](#前置要求)
- [子模块同步](#子模块同步)
- [Windows 编译](#windows-编译)
- [Linux 编译](#linux-编译)
- [Docker 构建 Linux 版本](#docker-构建-linux-版本)
- [WSL 构建 Linux 版本](#wsl-构建-linux-版本)
- [可选功能](#可选功能)
- [构建产物](#构建产物)
- [单元测试](#单元测试)
- [绿色包打包](#绿色包打包)

---

## 构建系统概览

项目使用 **CMake ≥ 3.16** 作为构建系统，顶层 `CMakeLists.txt` 依次引入各子项目：

```
ImageViewer/ (顶层)
├── ImageViewLib      # 图像处理核心静态库（始终构建）
├── ImageViewApp      # GUI 查看器（Windows / Linux）
├── ImageViewUtils    # 命令行工具集（Windows / Linux）
└── ImageViewTest     # 单元测试（始终构建）
```

### 构建要点

- **默认构建类型**：单配置生成器（MinGW Makefiles、Ninja、Unix Makefiles）未指定 `CMAKE_BUILD_TYPE` 时自动使用 `Release`，避免第三方库路径解析失败。
- **MSVC 全局选项**：`/utf-8`（源码含中文注释）、`NOMINMAX`、`WIN32_LEAN_AND_MEAN`、`_CRT_SECURE_NO_WARNINGS` 等；Windows 下统一定义 `_WIN32_WINNT=0x0601`（libwebp 要求）。
- **C++ 标准**：C++17（libheif 需要 C++20，见[可选功能](#可选功能)）。

### 第三方库集成方式

| 库 | 集成方式 | 说明 |
|----|---------|------|
| libwebp | ExternalProject 两阶段静态构建 | 独立 CMake 作用域构建后导入静态库；MinGW 下自动关闭 SIMD |
| libheif | 内嵌子模块静态构建 | 需 C++20（GCC ≥ 10 / MSVC ≥ 19.28），编译器不满足时自动禁用 |
| LibRaw | 内联静态构建 | 子模块无 CMakeLists，由 `ImageViewLib/io/CMakeLists.txt` 直接编译源码 |
| giflib | 直接编译源码 | 剔除工具程序与 MSVC 不兼容的源文件 |
| stb / TinyTIFF / nanosvg / Eigen | 源码 / 头文件引入 | 无需独立构建 |
| Dear ImGui / GLFW / GLAD | 源码引入 | ImGui 以 OBJECT 库编入 ImageViewApp |
| Google Test | 子模块独立构建（v1.18.0） | 供 ImageViewTest 使用；`BUILD_GMOCK=OFF`、`INSTALL_GTEST=OFF` |

各组件许可证、商业使用条件与静态链接义务见 [许可证与商业使用说明](licenses.md)。

### CMake 辅助脚本

| 脚本 | 用途 |
|------|------|
| `cmake/config.cmake` | 生成构建时间戳 `config.h` |
| `cmake/package.cmake` | 绿色包打包脚本（由打包目标调用） |
| `cmake/aarch64-linux-gnu.cmake` | Linux aarch64 交叉编译工具链文件 |

---

## 前置要求

- **CMake** ≥ 3.16
- **C++17** 编译器
  - Windows: MSVC 2022、MinGW-Posix 版本 (GCC ≥ 8) 或 MinGW-w64 (GCC ≥ 8)
  - Linux: GCC ≥ 8 或 Clang ≥ 10
- **OpenGL** 开发库（Linux 需安装 `libgl1-mesa-dev`）

---

## 子模块同步

```bash
cd ImageViewer
git submodule update --init --recursive
```

> HEIF/AVIF、Camera RAW、WebP 等可选功能依赖对应子模块（`ImageViewLib/io/libheif`、`ImageViewLib/io/libraw`、`ImageViewLib/io/libwebp` 等），未初始化时相关功能自动禁用。

---

## Windows 编译

### MinGW-w64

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

### Visual Studio 2022

```bash
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --parallel 8 --config Release
```

### Windows on ARM64

使用 VS 2022 的 ARM64 平台生成（与 x64 构建目录相互独立，避免缓存冲突）：

```bash
cmake -S . -B build-arm64 -G "Visual Studio 17 2022" -A ARM64
cmake --build build-arm64 --parallel 8 --config Release
```

> 说明：libwebp 在 ARM64 上自动使用 NEON 路径（SSE/AVX 源码被排除）；便携包名为
> `ImageViewer-win-arm64-portable`。运行验证需在 ARM64 设备（或 Windows on ARM 模拟器）上进行。

### MinGW 静态运行时

MinGW 构建时自动静态链接运行时（`-static-libgcc -static-libstdc++ -static`），绿色包无需附带 `libgcc`/`libstdc++`/`winpthread` DLL。

---

## Linux 编译

### 依赖预安装

```bash
apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev
```

### 本机构建

```bash
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 8
```

### Linux aarch64（x64 主机交叉编译）

在 x64 主机（Ubuntu 22.04 示例）上交叉编译 Linux aarch64 版本。产物命名自动带 `linux-arm64`。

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

---

## Docker 构建 Linux 版本

仓库提供 `docker/Dockerfile.linux` 和 `docker/build_linux.sh`，用于在 Docker 中生成 Linux x86_64 与 arm64 版本。脚本默认在 amd64 容器内原生构建 x86_64，并使用 `cmake/aarch64-linux-gnu.cmake` 交叉编译 arm64，同时生成两个绿色包。

### 前置条件

- Docker 20.10 或更高版本，并确保 Docker daemon 已启动；Windows/macOS 建议使用 Docker Desktop。
- 已初始化子模块：

```bash
git submodule update --init --recursive
```

- Windows 使用 Docker Desktop + WSL2，配置和步骤见下方 Windows 小节。

### Windows（Docker Desktop + WSL2）

仓库仍放在 `D:\VScode\sourcecode\ImageViewer` 时，WSL 中的路径是 `/mnt/d/VScode/sourcecode/ImageViewer`。推荐直接在 WSL2 终端执行构建。

1. 配置 Docker Desktop：

- 使用 WSL 2 based engine。
- 保持 Linux containers 模式，不要切换到 Windows containers。
- 在 `Settings > Resources > WSL Integration` 中启用 `ubuntu-24.04`。
- 建议分配至少 4 核 CPU、8 GB 内存；首次完整构建需要编译 libheif、AOM 等组件。

2. 从 Windows PowerShell 进入 WSL：

```powershell
wsl
```

3. 在 WSL 中检查 Docker：

```bash
cd /mnt/d/VScode/sourcecode/ImageViewer
docker version
docker info --format '{{.OSType}}'
docker run --rm --platform linux/amd64 ubuntu:22.04 uname -m
```

`docker info` 应输出 `linux`，`uname -m` 应输出 `x86_64`。如果提示 `docker: command not found`，检查 Docker Desktop 的 WSL Integration 是否已启用；如果提示无法连接 Docker daemon，先启动 Docker Desktop 并等待引擎就绪。

4. 初始化子模块并构建：

```bash
git submodule update --init --recursive
bash docker/build_linux.sh
```

脚本使用 amd64 容器交叉编译 arm64，不需要安装 QEMU/binfmt。不要手动改成 `--platform linux/arm64`，否则会变成模拟构建，速度更慢。

产物直接写回 Windows：

```text
D:\VScode\sourcecode\ImageViewer\build-docker-amd64\dist\ImageViewer-linux-x64-portable.tar.gz
D:\VScode\sourcecode\ImageViewer\build-docker-arm64\dist\ImageViewer-linux-arm64-portable.tar.gz
```

5. 换行与权限：

- 仓库根目录的 `.gitattributes` 会把 `*.sh` 和 `Dockerfile*` 固定为 LF。如果 `bash` 报 `$'\r': command not found`，在 WSL 中执行 `sed -i 's/\r$//' docker/build_linux.sh`。
- 如果 `/mnt/d` 出现 `Permission denied`，可改用 `bash docker/build_linux.sh --no-user`。
- `/mnt/d` 通过 DrvFs 访问，构建速度可能明显慢于 WSL 原生文件系统；如果耗时过长，可把仓库复制到 `~/src/ImageViewer` 后再构建。
- 首次构建需要下载 apt 依赖，确保 WSL 和 Docker Desktop 网络可用。

### 一键构建

```bash
./docker/build_linux.sh
```

如果提示没有执行权限，可执行 `chmod +x docker/build_linux.sh`，或改用 `bash docker/build_linux.sh`。

脚本会依次完成：

1. 构建 `imageviewer-linux-builder` 镜像。
2. 在 amd64 容器中构建 x86_64 版本。
3. 在同一个 amd64 容器中交叉编译 arm64 版本。
4. 调用 `package_ImageViewApp_portable` 生成两个绿色包。

默认使用完整功能配置：

```text
WITH_GIFLIB=ON
WITH_LIBWEBP=ON
WITH_LIBHEIF=ON
WITH_LIBRAW=ON
```

构建产物：

```text
build-docker-amd64/dist/ImageViewer-linux-x64-portable.tar.gz
build-docker-arm64/dist/ImageViewer-linux-arm64-portable.tar.gz
```

### 常用参数

```bash
# 只编译，不生成绿色包
./docker/build_linux.sh --no-package

# 只构建单个架构，便于调试
./docker/build_linux.sh --arch amd64
./docker/build_linux.sh --arch arm64

# WSL 下 /mnt/d 出现 Permission denied 时跳过 --user
./docker/build_linux.sh --no-user
```

### 手动执行

如需逐步排查，可以先构建镜像：

```bash
docker build --platform linux/amd64 \
  -f docker/Dockerfile.linux \
  -t imageviewer-linux-builder \
  docker
```

x86_64：

```bash
docker run --rm --platform linux/amd64 \
  -v "$PWD:/src" -w /src \
  imageviewer-linux-builder \
  bash -c '
    set -e
    cmake -S . -B build-docker-amd64 -G "Unix Makefiles" \
      -DCMAKE_BUILD_TYPE=Release \
      -DWITH_GIFLIB=ON -DWITH_LIBWEBP=ON \
      -DWITH_LIBHEIF=ON -DWITH_LIBRAW=ON
    cmake --build build-docker-amd64 --parallel "$(nproc)"
    cmake --build build-docker-amd64 --target package_ImageViewApp_portable
  '
```

arm64（交叉编译）：

```bash
docker run --rm --platform linux/amd64 \
  -v "$PWD:/src" -w /src \
  imageviewer-linux-builder \
  bash -c '
    set -e
    cmake -S . -B build-docker-arm64 -G "Unix Makefiles" \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake \
      -DWITH_GIFLIB=ON -DWITH_LIBWEBP=ON \
      -DWITH_LIBHEIF=ON -DWITH_LIBRAW=ON
    cmake --build build-docker-arm64 --parallel "$(nproc)"
    cmake --build build-docker-arm64 --target package_ImageViewApp_portable
  '
```

> 手动命令使用 Bash 语法；Windows PowerShell 请使用 `docker/build_linux.sh`，或改在 WSL/Git Bash 中执行。

### 验证产物

```bash
tar -tzf build-docker-amd64/dist/ImageViewer-linux-x64-portable.tar.gz | head
tar -tzf build-docker-arm64/dist/ImageViewer-linux-arm64-portable.tar.gz | head

docker run --rm -v "$PWD:/src" -w /src imageviewer-linux-builder \
  file build-docker-amd64/ImageViewApp/ImageViewApp \
       build-docker-arm64/ImageViewApp/ImageViewApp
```

预期 `file` 分别显示 `x86-64` 和 `ARM aarch64`。

### 注意事项

- Docker 镜像只负责编译和打包，不在容器内运行 GUI；运行仍需要 X11 和可用的 OpenGL 环境。
- 完整功能配置会编译 libheif、aom、libwebp、LibRaw 等组件，首次构建和 arm64 交叉编译耗时较长。
- arm64 包由 amd64 主机交叉编译生成时，`package_ImageViewApp_portable` 会尝试解析 arm64 运行库；镜像内的 `objdump` 包装器会优先使用 `aarch64-linux-gnu-objdump`。如果该步骤仍报错，可先用 `--no-package` 完成编译，再在 arm64 环境执行打包目标并验证；编译产物仍保留在 `build-docker-arm64/`。
- `build-docker-amd64/` 与 `build-docker-arm64/` 必须分开，避免 CMake 缓存中的架构信息互相污染。
- 首次构建在 Linux 主机上可能由容器用户写入构建目录；脚本会尽量使用当前用户运行容器。若目录已属于 root，可删除后重试或调整目录权限。

### 运行测试（可选）

镜像内置 `xvfb-run` 和 Mesa 软件渲染库，可在无显示环境下运行 CTest：

```bash
docker run --rm --platform linux/amd64 \
  -v "$PWD:/src" -w /src \
  imageviewer-linux-builder \
  bash -c 'xvfb-run -a ctest --test-dir build-docker-amd64 --output-on-failure'
```

> GPU 相关用例默认跳过；需要启用时在命令中加 `-e IMAGEVIEW_RUN_GPU_TESTS=1`。容器内走软件渲染（llvmpipe），速度较慢，但可以在没有 X11 显示的 CI 环境中完成基础回归。

---

## WSL 构建 Linux 版本

WSL 2 可以直接使用 Ubuntu 原生 GCC/CMake 构建 Linux 包，无需 Docker，适合本地调试和快速迭代。Windows 11 的 WSLg 还能直接运行 GUI 进行验证。

### 安装 WSL 2 与 Ubuntu

以管理员身份打开 PowerShell：

```powershell
wsl --install -d Ubuntu-24.04
wsl --set-default-version 2
wsl -l -v
```

首次启动按提示创建 Linux 用户。如果已安装 WSL，只需执行 `wsl --update` 更新内核；发行版名称以 `wsl -l -v` 的输出为准。

### 安装编译依赖

```bash
sudo apt update
sudo apt install -y build-essential cmake git nasm perl python3 \
  xorg-dev libgl1-mesa-dev
```

- `python3`：`ImageViewLib/opengl` 生成 `shaders_string.*` 时需要。
- `nasm` / `perl`：aom（HEIF/AVIF 依赖）在 x86_64 上生成 SIMD 代码时需要；缺失时会退化为无 SIMD 构建。
- `xorg-dev` / `libgl1-mesa-dev`：GLFW 与 OpenGL 的头文件和链接库。

### 获取源码

建议把仓库放在 WSL 原生文件系统（如 `~/src`），不要直接放在 `/mnt/c`、`/mnt/d`。DrvFs 跨文件系统访问会让 CMake 配置和编译明显变慢，且可能遇到权限与换行差异。

```bash
mkdir -p ~/src && cd ~/src
git clone --recurse-submodules <仓库地址> ImageViewer
cd ImageViewer

# 已有克隆时补全子模块
git submodule update --init --recursive
```

如果源码已经在 Windows 盘，可先复制到 WSL 文件系统再构建：

```bash
mkdir -p ~/src
rsync -a --exclude build --exclude 'build-*' --exclude out \
  /mnt/d/VScode/sourcecode/ImageViewer/ ~/src/ImageViewer/
```

### 构建与打包（x86_64）

```bash
cd ~/src/ImageViewer
cmake -S . -B build-linux -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux --parallel "$(nproc)"
cmake --build build-linux --target package_ImageViewApp_portable
```

产物：

```text
~/src/ImageViewer/build-linux/dist/ImageViewer-linux-x64-portable.tar.gz
```

### 构建与打包（aarch64 交叉编译）

与 Docker 方案不同，WSL 原生交叉编译需要先启用 multiarch 并安装 arm64 依赖，步骤见 [Linux aarch64](#linux-aarch64x64-主机交叉编译)，然后执行：

```bash
cmake -S . -B build-linux-arm64 -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake
cmake --build build-linux-arm64 --parallel "$(nproc)"
cmake --build build-linux-arm64 --target package_ImageViewApp_portable
```

产物：

```text
~/src/ImageViewer/build-linux-arm64/dist/ImageViewer-linux-arm64-portable.tar.gz
```

### 运行测试

```bash
cd ~/src/ImageViewer
ctest --test-dir build-linux --output-on-failure
```

GPU 相关用例默认跳过，需要启用时使用 `IMAGEVIEW_RUN_GPU_TESTS=1 ctest --test-dir build-linux --output-on-failure`；启用后会尝试创建隐藏的 GLFW/OpenGL 上下文，无显示或驱动不可用时会自动跳过。需要完整验证时，可在 Windows 11 + WSLg 下直接运行 `./build-linux/ImageViewApp/ImageViewApp` 检查 GUI。

### 在 Windows 中访问产物

- 在资源管理器地址栏输入 `\\wsl$\Ubuntu-24.04\home\<用户名>\src\ImageViewer\build-linux\dist`（发行版名称以 `wsl -l -v` 为准）。
- 或者在 WSL 中复制到 Windows 盘：

```bash
cp build-linux/dist/ImageViewer-linux-x64-portable.tar.gz /mnt/d/
```

### 注意事项

- 不要复用 Windows 的 `build/` 目录：生成器、路径分隔符和缓存中的编译器信息不同，请使用独立的 `build-linux/`。
- x64 与 aarch64 构建目录必须分开（`build-linux` 与 `build-linux-arm64`），避免 CMake 缓存互相污染。
- 完整功能构建会编译 libheif、aom、libwebp、LibRaw 等组件，耗时和内存占用较高；内存较小时降低并行度（如 `--parallel 4`），或配置时加 `-DWITH_LIBHEIF=OFF`。
- 切换分支或拉取代码后，如子模块指针变化，重新执行 `git submodule update --init --recursive`。
- 绿色包不包含 `/lib`、`/usr/lib` 下的系统库；目标机需具备 `libgl1`、`libx11-6`、`libxrandr2`、`libxinerama1`、`libxcursor1`、`libxi6` 等运行库。

---

## 可选功能

所有可选功能默认开启（`ON`），若对应子模块未初始化或编译器不满足要求则自动禁用。可在 CMake 配置时通过选项强制开关。

| 功能 | CMake 选项 | 默认值 | 依赖 | 说明 |
|------|------------|--------|------|------|
| GIF 支持 | `WITH_GIFLIB` | ON | [giflib](https://gitee.com/OpenMedia/giflib)（子模块已集成） | GIF87a/89a 多帧读写，RGBA 输出支持透明色 |
| WebP 支持 | `WITH_LIBWEBP` | ON | [libwebp](https://github.com/webmproject/libwebp)（子模块已集成） | WebP 编解码（stb_image 已提供解码回退） |
| HEIF/AVIF 支持 | `WITH_LIBHEIF` | ON | [libheif](https://gitee.com/OpenMedia/libheif)（子模块已集成） | 需 GCC ≥ 10 / C++20 |
| Camera RAW 支持 | `WITH_LIBRAW` | ON | [LibRaw](https://github.com/LibRaw/LibRaw)（子模块已集成） | 支持 .cr2 .nef .arw .dng 等格式 |

```bash
# 启用 HEIF/AVIF 支持
cmake -S . -B build -G "MinGW Makefiles" -DWITH_LIBHEIF=ON
cmake --build build --parallel 8

# 关示 GIF / HEIF 支持（加快编译）
cmake -S . -B build -G "MinGW Makefiles" -DWITH_GIFLIB=OFF -DWITH_LIBHEIF=OFF
```

---

## 构建产物

| 目标 | 输出 | 说明 |
|------|------|------|
| `ImageViewApp` | `ImageViewApp.exe`（Windows GUI）/ `ImageViewApp` | GUI 图像查看器 |
| `ImageView` | `libImageView.a`（静态库） | 图像处理核心库 |
| `formattrans` | `formattrans(.exe)` | 格式转换工具 |
| `scale` | `scale(.exe)` | 图像缩放工具 |
| `rotate` | `rotate(.exe)` | 图像旋转工具 |
| `imgproc` | `imgproc(.exe)` | 一站式图像处理工具（格式转换/旋转/缩放） |
| `ImageViewTest` | 单元测试可执行文件 | Google Test 测试集 |

---

## 单元测试

测试用例的资源路径相对于 `ImageViewTest/UnitTest/src`，请从该目录运行：

```bash
cmake --build build --config Release --target ImageViewTest
cd ImageViewTest/UnitTest/src
../../../build/ImageViewTest/UnitTest/Release/ImageViewTest.exe   # Windows (MSVC)
```

> MinGW 生成的可执行文件位于 `build/ImageViewTest/UnitTest/`（无 `Release/` 子目录）。

测试结构、CTest 测试项、过滤方式与覆盖范围见 [ImageViewTest 单元测试说明](imageviewtest-guide.md)。

---

## 绿色包打包

项目提供 `package_ImageViewApp_portable` 目标，用于生成只包含 `ImageViewApp` 和必要运行时依赖的绿色包。打包内容包括：

- `ImageViewApp` 主程序
- 命令行工具（`formattrans`、`scale`、`rotate`、`imgproc`）
- 语言文件（`ImageViewApp/res/*.lang`）
- 自动解析的非系统运行时依赖库（通过 `file(GET_RUNTIME_DEPENDENCIES)`）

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

## 常见问题

**Q: 配置时报 `No rule to make target .../Release/lib/libwebp.a`？**

顶层 CMakeLists 已默认将单配置生成器的 `CMAKE_BUILD_TYPE` 设为 `Release`。若手动指定了其他构建类型（如 Debug），请确保整个构建目录配置一致，不要混用不同构建类型的缓存；建议为不同构建类型使用独立构建目录（如 `build` 与 `build_rel`）。

**Q: HEIF/AVIF 始终被禁用？**

libheif 1.23 要求 C++20。请使用 GCC ≥ 10、Clang ≥ 12 或 MSVC ≥ 19.28（VS 2019 16.11+），并确认子模块已初始化：`git submodule update --init ImageViewLib/io/libheif`。

**Q: 交叉编译或 ARM64 构建时 CMake 缓存冲突？**

x64 与 ARM64 / 交叉编译请使用不同的构建目录（如 `build` 与 `build-arm64`），避免 CMake 工具链与架构相关缓存互相污染。
