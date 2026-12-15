# Docker 构建 Linux 版本

本目录提供 `Dockerfile.linux` 与 `build_linux.sh`，用于在 Docker 中构建 ImageViewer 的 Linux x86_64 与 arm64 绿色包。默认在 amd64 容器内原生构建 x86_64，并通过 `cmake/aarch64-linux-gnu.cmake` 交叉编译 arm64，无需 QEMU/binfmt。

## 前置条件

- Docker 20.10 或更高版本，且 Docker daemon 已启动；Windows/macOS 建议使用 Docker Desktop。
- 已初始化子模块：

```bash
git submodule update --init --recursive
```

- 下文命令均在仓库根目录执行。

## 构建镜像

镜像基于 Ubuntu 22.04，预装编译工具链、arm64 交叉编译器、GLFW/OpenGL 头文件以及 `xvfb`/Mesa 软件渲染库。

```bash
docker build --platform linux/amd64 \
  -f docker/Dockerfile.linux \
  -t imageviewer-linux-builder:latest \
  docker
```

## 一键构建

```bash
bash docker/build_linux.sh
```

如果提示没有执行权限，可执行 `chmod +x docker/build_linux.sh`，或继续使用 `bash docker/build_linux.sh`。

脚本会依次完成：

1. 构建（或复用）`imageviewer-linux-builder:latest` 镜像。
2. 在 amd64 容器中构建 x86_64 版本。
3. 在同一个 amd64 容器中交叉编译 arm64 版本。
4. 调用 `package_ImageViewApp_portable` 生成两个绿色包。

默认启用完整功能：

```text
WITH_GIFLIB=ON
WITH_LIBWEBP=ON
WITH_LIBHEIF=ON
WITH_LIBRAW=ON
```

### 常用参数

```bash
# 只编译，不生成绿色包
bash docker/build_linux.sh --no-package

# 只构建单个架构，便于调试
bash docker/build_linux.sh --arch amd64
bash docker/build_linux.sh --arch arm64

# 在 WSL 的 /mnt/d 下遇到 Permission denied 时跳过 --user
bash docker/build_linux.sh --no-user

# 查看帮助
bash docker/build_linux.sh --help
```

## 构建产物

```text
build-docker-amd64/dist/ImageViewer-<版本>-linux-x64-portable.tar.gz
build-docker-arm64/dist/ImageViewer-<版本>-linux-arm64-portable.tar.gz
```

## 手动使用镜像编译

如需逐步排查，可直接调用镜像。以下命令在仓库根目录执行（Bash 语法）。

x86_64：

```bash
docker run --rm --platform linux/amd64 \
  -v "$PWD:/src" -w /src \
  imageviewer-linux-builder:latest \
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
  imageviewer-linux-builder:latest \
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

> Windows PowerShell 不支持上述 `bash -c` 写法，请使用 `build_linux.sh`，或在 WSL/Git Bash 中执行。

## 验证产物

```bash
tar -tzf build-docker-amd64/dist/ImageViewer-<版本>-linux-x64-portable.tar.gz | head
tar -tzf build-docker-arm64/dist/ImageViewer-<版本>-linux-arm64-portable.tar.gz | head

docker run --rm -v "$PWD:/src" -w /src imageviewer-linux-builder:latest \
  file build-docker-amd64/ImageViewApp/ImageViewApp \
       build-docker-arm64/ImageViewApp/ImageViewApp
```

预期 `file` 分别显示 `x86-64` 和 `ARM aarch64`。

## 运行测试（可选）

镜像内置 `xvfb-run` 与 Mesa 软件渲染库，可在无显示环境下运行 CTest：

```bash
docker run --rm --platform linux/amd64 \
  -v "$PWD:/src" -w /src \
  imageviewer-linux-builder:latest \
  bash -c 'xvfb-run -a ctest --test-dir build-docker-amd64 --output-on-failure'
```

GPU 相关用例默认跳过；需要启用时在命令中加 `-e IMAGEVIEW_RUN_GPU_TESTS=1`。容器内使用 llvmpipe 软件渲染，速度较慢，但可在没有 X11 显示的 CI 环境中完成基础回归。

## 注意事项

- 镜像只负责编译和打包，不在容器内运行 GUI；运行仍需要 X11 与可用的 OpenGL 环境。
- 脚本使用 amd64 容器交叉编译 arm64，不需要安装 QEMU/binfmt。不要手动改成 `--platform linux/arm64`，否则会变成模拟构建，速度更慢。
- `build-docker-amd64/` 与 `build-docker-arm64/` 必须分开，避免 CMake 缓存中的架构信息互相污染。
- 完整功能会编译 libheif、aom、libwebp、LibRaw 等组件，首次构建和 arm64 交叉编译耗时较长。
- arm64 包由 amd64 主机交叉编译生成时，`package_ImageViewApp_portable` 会尝试解析 arm64 运行库；镜像内的 `objdump` 包装器会优先使用 `aarch64-linux-gnu-objdump`。如果该步骤仍报错，可先用 `--no-package` 完成编译，再在 arm64 环境执行打包目标并验证；编译产物仍保留在 `build-docker-arm64/`。
- 在 Linux 主机上，脚本默认以当前用户运行容器；若构建目录已属于 root，可删除后重试或调整目录权限。
- Windows 下通过 WSL2 使用 Docker 时，`/mnt/d` 走 DrvFs，构建速度可能明显慢于 WSL 原生文件系统；如耗时过长，可把仓库复制到 `~/src` 后再构建。
- 仓库根目录的 `.gitattributes` 会把 `*.sh` 和 `Dockerfile*` 固定为 LF。如果 `bash` 报 `$'\r': command not found`，在 WSL 中执行 `sed -i 's/\r$//' docker/build_linux.sh`。

不使用 Docker 时，可直接在 WSL 2 中原生构建，步骤见 [WSL 构建 Linux 版本](../doc/build-guide.md#wsl-构建-linux-版本)。

---

# Docker 构建 macOS 版本（osxcross 交叉编译）

`Dockerfile.macos` 与 `build_macos.sh` 使用 [osxcross](https://github.com/tpoechtrager/osxcross) 在 Linux 容器中交叉编译 macOS arm64 / x64 版本，并用 [rcodesign](https://github.com/indygreg/apple-platform-rs) 完成 ad-hoc 签名。适用于没有 Mac 但需要产出 `.app` 绿色包的场景；原生 macOS 构建仍是首选，见 [构建指南](../doc/build-guide.md#macos-编译)。

> 交叉编译只能验证「能编译、能打包」；GUI 运行、bundle 启动与 Gatekeeper 行为仍需在真机验证。

## Apple SDK（必须自备）

osxcross 需要 Apple SDK，而 SDK 的许可证**不允许随本仓库分发**，因此镜像构建时通过 `docker/sdk/` 传入，不进入 git：

- 默认方式（推荐，脚本会校验 sha256）：

```bash
bash docker/build_macos.sh --download-sdk
```

  这会下载 macOS 15.5 SDK（约 75 MB，来自社区的 GitHub Release）。该来源并非 Apple 官方分发渠道，请自行确认许可证与合规要求；也可以把该步骤换成下面的任一方式。

- 在 Mac 上使用 Xcode 自带的 `osxcross/tools/gen_sdk_package.sh` 打包 SDK，然后把生成的 `MacOSX*.sdk.tar.xz` 放到 `docker/sdk/`。
- 已有 SDK 归档时，直接指定路径：

```bash
bash docker/build_macos.sh --sdk /path/to/MacOSX15.5.sdk.tar.xz
```

`docker/sdk/` 中只能保留一个 `MacOSX*.sdk.tar.*` 文件；脚本会计算其 sha256 并作为 `--build-arg MACOS_SDK_SHA256` 传给镜像，构建阶段会再次校验。

## 一键构建

```bash
bash docker/build_macos.sh
```

脚本依次完成：

1. 检查 Docker、子模块与 SDK 归档。
2. 构建（或复用）`imageviewer-macos-builder:latest` 镜像；首次构建会编译 osxcross（20–40 分钟）。
3. 在 amd64 容器中交叉编译 arm64 与 x64，并调用 `package_ImageViewApp_portable`。
4. 校验产物：`file`、`otool -L`、`rcodesign print-signature-info`、bundle 资源与 zip 内容（不得包含插件）。

默认启用完整功能：`WITH_GIFLIB=ON`、`WITH_LIBWEBP=ON`、`WITH_LIBHEIF=ON`、`WITH_LIBRAW=ON`。

### 常用参数

```bash
# 只构建单个架构，便于排查
bash docker/build_macos.sh --arch arm64
bash docker/build_macos.sh --arch x64

# 只编译，不打包/签名
bash docker/build_macos.sh --no-package

# 重建镜像（例如修改了 Dockerfile 或更换 SDK）
bash docker/build_macos.sh --rebuild-image

# 指定镜像标签 / osxcross 编译并行度
bash docker/build_macos.sh --image my-macos-builder:dev --jobs 8

# 查看帮助
bash docker/build_macos.sh --help
```

## 构建产物

```text
build-docker-macos-arm64/dist/ImageViewer-<版本>-macos-arm64-portable.zip
build-docker-macos-x64/dist/ImageViewer-<版本>-macos-x64-portable.zip
```

zip 内包含 `ImageViewer.app`（已含 `Contents/Resources/*.lang`、`Contents/MacOS/ivplugin-host`）与 `formattrans`/`scale`/`rotate`/`imgproc` 四个命令行工具。与绿色包规则一致，**不含** `imagegl_plugin` 与 `plugins/`，它们由 `imagegl-plugin` 仓库单独发布。

## 手动使用镜像编译

```bash
docker run --rm --platform linux/amd64 \
  -e OSXCROSS_ARCH=arm64 \
  -v "$PWD:/src" -w /src \
  imageviewer-macos-builder:latest \
  bash -c '
    set -e
    cmake -S . -B build-docker-macos-arm64 -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=cmake/osxcross-macos.cmake \
      -DCODESIGN_EXECUTABLE=/usr/local/bin/rcodesign \
      -DCODESIGN_ARGS=sign
    cmake --build build-docker-macos-arm64 --parallel "$(nproc)"
    cmake --build build-docker-macos-arm64 --target package_ImageViewApp_portable
  '
```

`OSXCROSS_ARCH` 选择目标架构（`arm64` 或 `x64`）；工具链默认从 `/opt/osxcross` 读取 osxcross，可用 `-DOSXCROSS_ROOT=...` 覆盖。

## 验证产物

```bash
docker run --rm --platform linux/amd64 \
  -v "$PWD:/src" -w /src \
  imageviewer-macos-builder:latest \
  bash -c '
    file build-docker-macos-arm64/dist/ImageViewer/ImageViewer.app/Contents/MacOS/ImageViewer
    otool -L build-docker-macos-arm64/dist/ImageViewer/ImageViewer.app/Contents/MacOS/ImageViewer
    rcodesign print-signature-info build-docker-macos-arm64/dist/ImageViewer/ImageViewer.app
    unzip -l build-docker-macos-arm64/dist/ImageViewer-*-macos-arm64-portable.zip
  '
```

预期 `file` 显示 `Mach-O 64-bit executable arm64`（x64 为 `x86_64`），`otool -L` 只引用 `/usr/lib` 与 `/System/Library` 下的系统库。

## 注意事项

- macOS 单元测试无法在 Linux 上运行；`build_macos.sh` 只做编译、打包与产物自检。
- 镜像内的签名是 ad-hoc（无 Developer ID、未公证）。首次打开需要右键「打开」或在系统设置中放行。
- 镜像基于 `ubuntu:24.04`（clang 18 / CMake 3.28）。若 osxcross `stable` 分支与当前 clang 不兼容，可在 Dockerfile 中把 `BUILD_FLAVOR` 改为 `llvm` 后 `--rebuild-image`。
- osxcross 使用固定 commit 与固定 SDK sha256；升级 osxcross 时同步更新 `Dockerfile.macos` 顶部的 ARG 与本文档。
- Windows 下构建目录位于 D 盘时通过 DrvFs/9p 挂载，第三方库（aom、libheif 等）编译会明显变慢；如耗时过长，可把仓库复制到 WSL 原生文件系统后再构建。
- 镜像构建完成后可用 `docker builder prune -f` 清理构建缓存，保留 `imageviewer-macos-builder:latest` 供后续复用。


