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
