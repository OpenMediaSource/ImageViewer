# Windows 绿色包发布方案

## 目标

只发布最小可运行绿色包：

```text
ImageViewer/
├── ImageViewApp.exe
└── 必要 DLL
```

不打包 `LICENSE`、`README`、示例图片、`resource`、`formattrans.exe`、`imgui.ini`、测试资源和构建目录。

## Release 构建

推荐构建命令：

```bash
cmake -S . -B build_rel -G Ninja -DCMAKE_BUILD_TYPE=Release -DWITH_LIBWEBP=ON -DWITH_LIBHEIF=OFF
cmake --build build_rel --target ImageViewApp
```

生成的主程序通常位于：

```text
build_rel/ImageViewApp/ImageViewApp.exe
```

第一版绿色包建议开启 WebP，暂时关闭 HEIF/AVIF，避免引入较重的 HEIF 运行时依赖。

## DLL 依赖检查

打包前检查可执行文件依赖：

```bash
objdump -p build_rel/ImageViewApp/ImageViewApp.exe | grep "DLL Name"
```

这些 Windows 系统 DLL 不需要打包：

```text
KERNEL32.dll
USER32.dll
GDI32.dll
OPENGL32.dll
DWMAPI.dll
SHELL32.dll
COMDLG32.dll
ADVAPI32.dll
OLE32.dll
OLEAUT32.dll
WS2_32.dll
```

如果检查结果包含以下非系统 DLL，需要复制到 `ImageViewApp.exe` 同级目录：

```text
libwinpthread-1.dll
libgcc_s_*.dll
libstdc++-6.dll
libwebp*.dll
libheif*.dll
```

当前 `ImageViewApp/CMakeLists.txt` 已经使用：

```cmake
-static-libgcc
-static-libstdc++
-static
```

因此 `libgcc`、`libstdc++`、`libwinpthread` 通常应已静态链接进 `ImageViewApp.exe`。依赖检查时重点确认是否仍异常依赖：

```text
libwinpthread-1.dll
libwebp*.dll
```

## 打包命令

项目已提供 CMake 绿色包 target：

```bash
cmake --build build_rel --target package_ImageViewApp_portable
```

该 target 会自动：

1. 构建 `ImageViewApp.exe`。
2. 创建发布目录。
3. 复制 `ImageViewApp.exe`。
4. 扫描并复制必要的非系统 DLL。
5. 使用 CMake 自带压缩能力生成 ZIP。

输出目录：

```text
build_rel/dist/ImageViewer/
```

最终产物：

```text
build_rel/dist/ImageViewer-win64-portable.zip
```

Linux 下同一 target 会生成：

```text
build_rel/dist/ImageViewer-linux-x64-portable.tar.gz
```

当前 Windows 静态链接正常时，包内通常只有：

```text
ImageViewer/ImageViewApp.exe
```

Linux 包会复制 `ImageViewApp`，并尽量复制非系统运行时依赖到 `ImageViewer/` 目录。Windows 如果未来引入动态第三方 DLL，打包脚本也会尽量自动复制到 `ImageViewer/` 目录。

## 验证

1. 解压 `ImageViewer-win64-portable.zip` 到新目录。
2. 双击运行 `ImageViewApp.exe`。
3. 打开常见图片格式验证基础功能。
4. 如果启用了 WebP，额外测试 `.webp` 图片。
5. 在干净 Windows 环境中确认不会提示缺少 DLL。
