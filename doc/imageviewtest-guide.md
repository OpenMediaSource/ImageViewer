# ImageViewTest 单元测试说明

ImageViewTest 基于 Google Test，用于验证 ImageViewLib 的核心容器、格式转换、编解码、GPU 路径与性能统计。测试始终随主工程构建，不参与绿色包打包。

---

## 目录

- [测试结构](#测试结构)
- [构建](#构建)
- [运行](#运行)
- [CTest 测试项](#ctest-测试项)
- [测试过滤](#测试过滤)
- [YUV 色彩矩阵测试](#yuv-色彩矩阵测试)
- [测试数据与工作目录](#测试数据与工作目录)
- [覆盖范围](#覆盖范围)
- [新增测试](#新增测试)

---

## 测试结构

```text
ImageViewTest/
├── CMakeLists.txt
├── gtest/                      # Google Test 子模块（v1.18.0）
└── UnitTest/
    ├── CMakeLists.txt          # ImageViewTest 可执行文件与 CTest 配置
    └── src/
        ├── main.cpp            # InitGoogleTest + RUN_ALL_TESTS
        ├── test.h
        ├── testdef.h           # 测试数据结构
        ├── testdata.h          # 原始像素测试样本与路径宏
        ├── testImageCore.cpp   # Mat、PNM 按通道写入、TIFF/RAW/SVG/HDR、ImRead/ImWrite
        ├── testImageFormats.cpp# TGA/QOI/PSD/ICO/ICNS/DDS/KTX 读写与格式能力
        ├── testImageEval.cpp   # 直方图、PSNR
        ├── testTransferFunc.cpp# 格式转换、GPU 转换、YUV 色彩矩阵
        ├── testAnime4K.cpp     # GPU 缩放/降噪/修复/后处理与格式转换器
        └── testPerfStat.cpp    # 性能统计与 Perfetto trace
```

---

## 构建

测试目标为 `ImageViewTest`，构建主工程时默认包含。完整工具链与构建目标列表见 [编译指南](build-guide.md#构建目标)；本节只列测试相关命令。

```bash
cmake --build build --config Release --target ImageViewTest
```

生成位置：

```text
build/ImageViewTest/UnitTest/Release/ImageViewTest.exe   # MSVC
build/ImageViewTest/UnitTest/ImageViewTest.exe           # MinGW
build/ImageViewTest/UnitTest/ImageViewTest               # Linux
```

---

## 运行

推荐从源码目录 `ImageViewTest/UnitTest/src` 启动，保证相对资源路径可用：

```bash
cd ImageViewTest/UnitTest/src
../../../build/ImageViewTest/UnitTest/Release/ImageViewTest.exe   # Windows (MSVC)
```

MinGW：

```bash
cd ImageViewTest/UnitTest/src
../../../build/ImageViewTest/UnitTest/ImageViewTest.exe
```

Linux：

```bash
cd ImageViewTest/UnitTest/src
../../../build/ImageViewTest/UnitTest/ImageViewTest
```

也可以直接用 CTest（无需手动切换目录）：

```bash
ctest --test-dir build -C Release --output-on-failure
```

---

## CTest 测试项

`UnitTest/CMakeLists.txt` 注册了 4 个测试项：

| 测试项 | 命令 | 说明 |
|--------|------|------|
| `ImageViewTest` | `ImageViewTest` | 全量测试，默认 BT.601 |
| `ImageViewTestYuvMatrixBt601` | `ImageViewTest --gtest_filter=YuvMatrixBt601*` | 仅 BT.601 矩阵套件 |
| `ImageViewTestYuvMatrixBt709` | `ImageViewTest --gtest_filter=YuvMatrixBt709*` | 仅 BT.709 矩阵套件 |
| `ImageViewTestYuvMatrixBt2020` | `ImageViewTest --gtest_filter=YuvMatrixBt2020*` | 仅 BT.2020 矩阵套件 |

```bash
# 只跑某一项
ctest --test-dir build -C Release -R ImageViewTestYuvMatrixBt709 --output-on-failure

# 查看详细输出
ctest --test-dir build -C Release -V
```

---

## 测试过滤

直接运行可执行文件时使用 Google Test 参数：

```bash
# 列出所有测试
ImageViewTest --gtest_list_tests

# 按套件过滤
ImageViewTest --gtest_filter=ImageCore.*
ImageViewTest --gtest_filter=FormatConverter.*:GlFormatTrans.*

# 排除某项
ImageViewTest --gtest_filter=-Anime4K.GpuPresetsWhenRequested

# 重复运行（排查偶发问题）
ImageViewTest --gtest_repeat=5 --gtest_break_on_failure
```

---

## YUV 色彩矩阵测试

色彩矩阵在进程内首次转换时解析一次，因此不能在同一进程里切换矩阵。CTest 为 BT.601/709/2020 分别启动独立进程，并通过环境变量指定矩阵：

```text
IMAGE_YUV_COLOR_MATRIX=bt601
IMAGE_YUV_COLOR_MATRIX=bt709
IMAGE_YUV_COLOR_MATRIX=bt2020
```

矩阵套件在解析结果与自身不匹配时会打印 `[ SKIPPED ]` 并直接返回（保留手动跳过逻辑以配合独立的 CTest 进程），所以全量 `ImageViewTest` 在默认 BT.601 下仍能保持绿色。

手动验证某个矩阵：

```bash
# Linux / macOS
IMAGE_YUV_COLOR_MATRIX=bt709 ImageViewTest --gtest_filter=YuvMatrixBt709*

# Windows PowerShell
$env:IMAGE_YUV_COLOR_MATRIX = "bt709"
.\ImageViewTest.exe --gtest_filter=YuvMatrixBt709*
Remove-Item Env:IMAGE_YUV_COLOR_MATRIX
```

矩阵相关测试包括：

- `RgbToYuvKnownValues`：RGB→NV12 的已知 Y/Cb/Cr 值；
- `RoundTripPrimaries`：RGB→NV12→RGB 原色往返；
- `GlCpuConsistency`：GPU 与 CPU 的 NV12→RGBA 结果一致性（GPU 不可用时跳过）；
- `YuvMatrixFallback.DefaultResolvesToBt601`：无环境变量/配置时回退 BT.601。

---

## 测试数据与工作目录

- 原始像素样本位于 `resource/testImage/`（如 `test_nv12.yuv`、`test_rgba.rgb`）；
- 测试输出写入 `resource/outImage/`；
- `testdata.h` 默认使用相对路径 `../../../resource/testImage/`，因此从 `ImageViewTest/UnitTest/src` 运行最稳妥；
- `testImageCore.cpp` 通过 `__FILE__` 定位资源目录，不依赖当前工作目录；
- 部分测试会在当前目录生成临时文件（如 `test_p6.ppm`、`test_p6_rgba.ppm`、`test_p5_rgb.pgm`、`test.hdr`、`test.svg`），结束后自行删除。

---

## 覆盖范围

| 测试文件 | 主要套件 | 覆盖内容 |
|----------|----------|----------|
| `testImageCore.cpp` | `ImageCore` | `Mat` 构造/克隆/ROI/YUV 外部内存、PPM 往返、PNM 按通道写入（RGBA→PPM 丢弃 Alpha、灰度→PPM 扩展、RGB→PGM 转灰度）、TIFF/XBM/HDR/SVG/RAW 读取、`ImProbe`、`ImRead` 所有权、`ImWrite` 错误处理 |
| `testImageFormats.cpp` | `ImageFormats` | TGA/QOI 读写往返、PSD 合成图解码、QOI/ICO/ICNS/DDS(DXT1/3/5)/KTX 解码、格式能力查询、`ImProbe` 映射 |
| `testImageEval.cpp` | `ImageHistogram`、`PSNR` | 直方图统计与重置、PSNR 已知值/对称性/参数校验 |
| `testTransferFunc.cpp` | `Nv12TiledSwizzle`、`Nv21PixelOrder`、`GlFormatTrans`、`YuvMatrix*` | NV12 tile 重排、NV21 通道顺序、RGBA/RGB24→YUV 编码、P010/YUY2、YUV 往返、奇数尺寸拒绝、三种色彩矩阵 |
| `testAnime4K.cpp` | `Anime4K`、`FormatConverter`、`Denoise`、`VideoPost`、`Restore`、`Deblur` | GPU 缩放预设/回退/状态恢复、格式转换器与 Bayer 插值、降噪/修复/后处理、自定义 shader 链 |
| `testPerfStat.cpp` | `PerfStat`、`PerfTrace` | 计时记录/聚合/重置/快照、逐条事件的时间戳顺序与 4096 上限、作用域计时、trace 启停与非法路径 |

GPU 相关测试在无可用 OpenGL 环境时会自行跳过，CPU 测试不受影响。

---

## 新增测试

1. 在 `UnitTest/src` 下新建 `testXxx.cpp` 或追加到现有文件；
2. 使用 `TEST(套件名, 用例名)`，`main.cpp` 已调用 `InitGoogleTest`；
3. 需要原始像素样本时复用 `testdata.h` 的路径宏；
4. 需要 GPU 时先调用 `ImageGL::GlInitHeadless()` 并用 `GlFormatConvertSupported()` 判断，不可用则打印跳过信息后返回；
5. 重新构建即可，`aux_source_directory` 会自动纳入新源文件，无需修改 CMake。
