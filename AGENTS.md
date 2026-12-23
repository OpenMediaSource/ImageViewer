# AGENTS.md — ImageViewer 开发指引

本文件面向在本仓库中工作的 AI/自动化代理与开发者。开始修改前先读完本文件与
`README.md`；细节文档见 `doc/`。

## 项目概览

ImageViewer 是一个 C++17 / CMake 的跨平台图像工具集：

| 模块 | 产物 / 目标 | 说明 |
|------|-------------|------|
| `ImageViewLib/` | 静态库 `ImageView`（含 OBJECT 库 `ImageIO`） | CPU 图像核心：`Mat`、格式体系、编解码（含 HDR/SVG）、格式转换、缩放/旋转/降噪、EXIF 元数据、日志/性能统计 |
| `ImageViewApp/` | 可执行 `ImageViewApp` + `ivplugin-host` | Dear ImGui + OpenGL(GLFW) 桌面查看器，多模式（见 `app.h` 的 `AppMode`），并承载进程外插件宿主 |
| `ImageViewUtils/` | `formattrans` / `scale` / `rotate` / `imgproc` | 命令行工具，链接 `ImageView` |
| `ImageViewTest/` | `ImageViewTest`（gtest） | 单元测试，不随发行包分发 |

依赖方向：`ImageViewApp -> ImageView -> ImageIO / 第三方库`；
`ImageViewApp -> imageplugin_runtime -> image-plugin-sdk`；
`ImageViewTest -> ImageView + gtest`；CLI 工具 `-> ImageView`。

GPU 图像处理（Anime4K、水印、SDR↔HDR、GPU 格式转换）已拆分到独立仓库
`imagegl-plugin`，以进程外插件方式加载；本仓库只保留宿主与 C ABI 适配层。

## 目录速览

```text
CMakeLists.txt          顶层配置（解析 version.h、默认静态 MSVC CRT、/utf-8、全局宏）
cmake/                  config.cmake / package.cmake / aarch64-linux-gnu.cmake
docker/                 Linux 构建镜像与脚本
ImageViewLib/
  common/               imagedefines.h：平台宏、错误码 (STATUS_*)；imagebuffer.h；
                        imagecolorinfo.h
  image/                Mat (image.*)、格式枚举 (imageformat.*)、RGB/YUV/BAYER 转换、
                        imagemetadata.*（EXIF 数据模型与 ImReadMetaData）
  io/                   编解码与格式探测 (imageinfo.h)、imagemetareader.*、imagehdr.*、
                        imagesvg.*、第三方子模块
  process/              格式转换、色彩空间、色彩矩阵、缩放、旋转、去噪
  utils/                imageutils.*（文件/MD5）、md5.*、imageeval.*（直方图/PSNR）、
                        log.*（LOGI/LOGE）、perfstat.*、imagetrace.*
ImageViewApp/
  app/                  app.*、各模式 .cpp、batch_*/split/superres/restore/hdr* 面板、
                        job_*.cpp、image_loader.*、image_gl.*、i18n.*、platform_paths.*
                        （可执行文件/资源/配置目录解析）
  res/i18n_zh_CN.lang   中文翻译（key=value）
  res/macos/Info.plist.in  macOS bundle 信息模板
  imgui/                Dear ImGui 子模块
  uitools/              ImGui 控件：文件对话框、可缩放图像、内存编辑器、像素探针、
                        Toast、spinner、文本编辑器
  plugins/              进程外插件宿主，三个子模块：image-plugin-sdk（C ABI + 线协议）、
                        ivplugin-client（imageplugin_runtime）、ivplugin-host（沙箱与
                        ivplugin-bench）
ImageViewUtils/         命令行工具与内部签发工具
ImageViewTest/          gtest 子模块 + UnitTest/src/test*.cpp
ThirdParty/             glad、glfw 子模块
resource/               测试图片 (testImage/)、输出 (outImage/)、应用资源 (res/)
doc/                    项目说明、编译指南、CODING_STYLE.md、API 文档等
```

## 构建

### 子模块

首次检出必须初始化子模块；部分编解码器（HEIF/AVIF/RAW/WebP/TIFF/GIF）缺失时会
在配置阶段自动禁用：

```bash
git submodule update --init --recursive
```

### 本工作区（已验证）

本工作区已有 `build-x64/`（CMake 生成器 `Visual Studio 17 2022`，平台 `x64`）。
日常改 GUI/compare 用：

```bash
cmake --build build-x64 --config Release --target ImageViewApp
```

产物：`build-x64/ImageViewApp/Release/ImageViewApp.exe`。

### 从零配置（Windows MSVC）

```bash
cmake -S . -B build-x64 -G "Visual Studio 17 2022" -A x64
cmake --build build-x64 --config Debug --target ImageViewApp --parallel 8
```

### 单配置生成器（MinGW / Ninja / Unix Makefiles）

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ImageViewApp --parallel 8
```

未指定 `CMAKE_BUILD_TYPE` 时默认 `Release`（避免第三方库 `$<CONFIG>` 路径为空）。
多配置生成器必须用 `--config Debug|Release` 明确配置。不同生成器/架构使用独立
构建目录，例如 `build`、`build-x64`、`build-arm64`、`build-linux`、`build-macos`。

### macOS（AppleClang，本机或 CI `macos-15`）

```bash
xcode-select --install                       # AppleClang / codesign / SDK
cmake -S . -B build-macos -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-macos --target ImageViewApp --parallel 8
```

产物是 bundle：`build-macos/ImageViewApp/ImageViewer.app`（可执行文件在
`Contents/MacOS/ImageViewer`），用 `open` 启动；构建期会把 `res/*.lang` 与
`ivplugin-host` 暂存进 bundle。默认 `CMAKE_OSX_DEPLOYMENT_TARGET=11.0`。只支持单架构
（默认按宿主架构；Intel/x64 用 `-DCMAKE_OSX_ARCHITECTURES=x86_64`），同时指定
`arm64;x86_64` 会被 CMake `FATAL_ERROR` 拒绝。`uitools/ImGuiFD` 是禁改
第三方，其 `_stat` 问题由 `ImageViewApp/CMakeLists.txt` 里的源文件级 `-D_stat=stat`
解决；`.lang` 与配置路径分别由 `platform_paths.cpp` 的 `ResourceDir` /
`ConfigDir`（`~/Library/Application Support/ImageViewer`）解析。

### 构建要点（改代码前必读）

- MSVC 静态 CRT：`/MT`（Release）/`/MTd`（Debug），全局设定，**不要**按目标覆盖
  `CMAKE_MSVC_RUNTIME_LIBRARY`，否则绿色包会重新依赖 VC++ 运行库。
- `ImageViewLib` 使用 MSVC `/W3 /WX`，`ImageViewUtils` 使用 `/W4 /WX`：**新增警告会导致
  编译失败**，提交前必须编译通过。
- `ImageViewApp`、`ImageViewLib` 用 `file(GLOB ... CONFIGURE_DEPENDS)`，新增
  `app/*.cpp` 或库内 `.cpp` 一般自动纳入。
- `ImageViewUtils` 与 `ImageViewTest/UnitTest` 用 `aux_source_directory`：**新增源文件
  后必须重新执行一次 `cmake -S . -B <build>`**。
- 可选编解码器默认开启，可用 `-DWITH_GIFLIB=OFF -DWITH_LIBWEBP=OFF -DWITH_LIBHEIF=OFF -DWITH_LIBRAW=OFF` 精简构建。
- GPU 算子由 imagegl-plugin 提供；插件的两端来自第三方仓库子模块——`ivplugin-host`
  （沙箱）与 `ivplugin-client` 的 `imageplugin_runtime`（运行时），本仓库只做接入与
  打包，不再维护内联实现。客户端支持 `<app>/plugins/plugins.conf` 多插件与
  `priority` / `op.<name>` 调度；[plugins.conf 格式与调度语义](../ImageViewApp/plugins/ivplugin-client/README.md) 见子模块 README。本地自测可用
  `-DIMAGEVIEWER_PLUGIN_DLL=<imagegl_plugin.dll>` 与
  `-DIMAGEVIEWER_PLUGIN_LICENSE=<imagegl_plugin.lic>` 在构建后暂存到
  `<app>/plugins/imagegl/`；绿色包会删除并校验这两类文件。

## 测试

构建并运行测试（使用与本工作区一致的构建目录）：

```bash
cmake --build build-x64 --config Release --target ImageViewTest --parallel 8
ctest --test-dir build-x64 -C Release --output-on-failure
```

直接运行（建议在源码目录，保证 `resource/` 相对路径可用）：

```bash
cd ImageViewTest/UnitTest/src
../../../build-x64/ImageViewTest/UnitTest/Release/ImageViewTest.exe --gtest_filter=ImageCore.*
```

要点：

- 4 个 CTest 项：全量 + BT.601/709/2020 YUV 矩阵各一（矩阵每进程解析一次，需独立进程）。
- GPU 专用套件（`testAnime4K.cpp`、`testGlHdr2Sdr.cpp`、`testSdr2Hdr.cpp`）随 GPU 模块
  迁至 imagegl-plugin，`UnitTest/CMakeLists.txt` 用 `list(FILTER ...)` 排除，本仓库不再编译；
  CPU 侧 HDR 路径由 `testHdr2SdrSource.cpp`、`testHdr2SdrToneMap.cpp`、`testHeif10.cpp` 覆盖。
- 新增测试：在 `ImageViewTest/UnitTest/src/` 新建 `testXxx.cpp`，用 `TEST(Suite, Case)`；
  重新 configure 后构建。
- 改动核心库/编解码/格式转换时**必须**跑相关测试；仅改 GUI 也至少保证 `ImageViewApp` 编译通过。

## 版本与发布

- 版本号唯一来源是 `ImageViewApp/app/version.h` 的 `IMAGEVIEWER_VERSION_MAJOR/MINOR/PATCH`。
  顶层 `CMakeLists.txt` 解析它生成 `project(... VERSION ...)`，绿色包名、窗口标题与“关于”
  窗口全部由它派生。**不要**在别处再写一份版本号（`ImageViewApp` 的 `project()` 已刻意不带
  VERSION；`version.h` 里的版本字符串也是由三个数字拼出来的）。
- 短 commit 由 CMake 注入为 `IMAGEVIEWER_GIT_COMMIT`，用于“关于”窗口区分构建。
- 发版：改 `version.h` → 提交 → 在该提交打 `vX.Y.Z` tag。`.github/workflows/release.yml`
  会先校验 tag 与 `version.h` 一致，再构建 Windows x64/ARM64、Linux x64/ARM64 与
  macOS arm64/x64 六种绿色包；`.github/workflows/ci.yml` 是 push/PR 门禁
  （Windows MSVC x64 + Linux GCC x64 + macOS AppleClang arm64，configure/build/ctest）。
  两个流水线都依赖子模块，修改 `.gitmodules` 或新增子模块时要同步考虑 CI。
- Gitee 镜像仓（`OpenMedia/ImageViewer`）只镜像代码：发行版与二进制由
  `.github/workflows/release-gitee.yml` 在 GitHub release **published 之后**同步
  （`.github/scripts/sync_gitee_release.py`，幂等；上传前按 1GB 预算腾空间，上传后保留最近
  5 个版本的二进制并始终保护当前回填版本；工作流全局串行并校验 `SHA256SUMS.txt`）。
  不要把这个同步挂到 draft 阶段，否则国内镜像会早于 GitHub 上线。

## 代码约定

完整规范见 `doc/CODING_STYLE.md`，要点：

- 命名空间、类型、函数用 PascalCase；变量用 camelCase；缩写词全大写
  （`YUV`/`RGB`/`MD5`/`PSNR`/`GL`）。
- 枚举：`enum class` 值 PascalCase；传统 unscoped enum 用带前缀 SCREAMING_SNAKE
  （`IMAGE_FORMAT_NV12`、`STATUS_OK`）。
- 类/结构体私有成员 `camelCase_`（尾下划线，禁止 `m_`）；聚合结构体公开成员纯 camelCase。
- 编译期/静态常量 `kPascalCase`（如 `kMaxRecentFiles`）；全局变量 `g_` 前缀；宏 SCREAMING_SNAKE。
- 头文件 include guard 与文件名一致；头文件内禁止 `using namespace std;`。
- 禁止改第三方代码：`Eigen`、`ImageViewLib/io/` 下的子模块、`ImageViewApp/imgui`、
  `ImageViewApp/uitools`、`ImageViewApp/plugins/image-plugin-sdk`、`ImageViewTest/gtest`、
  `ThirdParty/`、`cmdline.h`、`xgetopt`。
- 源码为 UTF-8（含中文注释）；MSVC 已全局 `/utf-8`。
- 注释解释“为什么”而非复述代码；与周边文件风格保持一致。

### UI 字符串与国际化

所有面向用户的字符串用 `_T("English text")` 包裹（`_T` = `i18n::Translate`）。英文即
key 本身；中文翻译写在 `ImageViewApp/res/i18n_zh_CN.lang`，格式 `英文原文=中文`：

```cpp
ImGui::TextUnformatted(_T("Recompute"));
```

新增可翻译文案时同步在 `.lang` 增加对应行（键需与 `_T()` 中的字符串完全一致；
`#` 开头为注释，行内 `\n` 会被还原为换行）。

### 日志与错误码

- 日志：`LOGI` / `LOGE` / `LOGW` 等（`ImageViewLib/utils/log.h`）。
- 返回值/状态：统一错误码 `STATUS_*`（`common/imagedefines.h`），不要自造裸整数错误码。

## 关键领域知识

- 图像容器 `Image::Mat`（类 OpenCV API），高层读写 `Image::ImRead` / `Image::ImWrite`；
  格式转换 `ImageProcess::ImageBufferView` + `ImageProcess::*`。
- 格式体系：`Format::ImgFormat`（`imageformat.h`）是唯一真源。`Format::IsNormalFormat(f)`
  为 `f <= IMAGE_FORMAT_NORMAL_MAX`（注意 `IMAGE_FORMAT_NONE` 也会返回 true）；YUV/RGB/
  GRAY/BAYER 原生格式在其后。能力查询用 `Format::QueryReadableFormats()` /
  `Format::GetFormatCapability()` / `Format::GetExtensionsFromFormat()`。
- 探测：`Image::ImProbe(path, w, h, channels, format, size)` 只解析头部，成功返回 0；
  失败返回 -1（需要用户手动给定尺寸/格式）。它内部用 `imageinfo::Parse` + 扩展名猜测，
  可能对裸数据产生误判——判定“普通图片 vs 原生格式”时不要只信内容探测。
- App 模式：`AppContext::currentMode`（`AppMode`）：VIEWER / COMPARE / BATCH_FMTTRANS /
  BATCH_SCALE / BATCH_POST / BATCH_RENAME / BATCH_WATERMARK / SUPER_RES / RESTORE /
  SDR2HDR / HDR2SDR。
- 耗时操作走后台线程 + job 结构（`job_*.cpp`、`image_loader.cpp`）；UI 线程只负责
  pump 结果、上传纹理和绘制。新增重活不要阻塞 UI 线程。
- Compare 模式（`ImageViewApp/app/compare.cpp`）：A/B 两个 pane 的文件行通过
  `RenderPaneRow` 共享布局；原生格式（raw 像素 dump）在文件行内显示
  `W/H/Scope/Format` 控件，由 `pane.nativeFormat` 控制。`InitPaneFormatSettings`
  用“扩展名 + 内容探测”共同判定普通图片，避免 raw 文件被启发式误判后丢失控件。
- 插件门控：`Image Accelerate` 的四项、`Batch > Batch Post-process`、图像窗口
  `Operation > Deblur...` 都要求 `Plugins::GetImagePluginClient().Available()` 且
  `HasOp(...)` 为真，否则菜单项置灰，并显示聚合 `LastError()`（清单/旧探测路径）。
  `Plugin` 菜单逐插件展示状态、优先级与路径；`ReloadPlugin(id)` 单条刷新，空 id 全量
  重新发现。`AllocatePluginTargetForOp` / `AllocateArenaFor(opcode, ...)` 把目标缓冲
  绑定到对应算子选中的宿主。`Batch > Batch
  Watermark` 始终可用：插件可用时优先走 `IVP_OP_WATERMARK`，否则回退到
  `ImageProcess::WatermarkImage` / `Image::ImWatermark` 的 CPU 实现。单图去噪
  （`denoise_job`）同样是 CPU 实现，不依赖插件。
- 单图 `Operation` 菜单：Format Trans / Denoise / Deblur... / Scale / Split Frames...。
  `Split Frames` 只接受原生多帧原始数据（宽高由窗口 W/H 控件给出），按字节区间复制；
  命名模板与重命名共用 `job_utils.cpp` 的 `ExpandRenameTemplate`（`{name}`、`{index}`）。
- 元数据：`Image::ImReadMetaData(path, format, out)` 只读文件不解码像素，解析 EXIF/GPS；
  GUI 在加载线程调用，结果缓存在 `ImageContext::metadata`，由 `View > InfoPanel` 展示。
- HDR：`ImageViewLib/io/imagehdr.*` 同时提供“解码为原始 PQ/HLG/线性样本”和 CPU
  色调映射（`ImageHdr::ToneMapHdr2Sdr` / `ToneMapRadiance2Sdr`）；`ImRead` 默认返回
  已色调映射的 8 位显示数据，保持精度请走 `ReadFrame16`。
- CPU 水印：`ImageProcess::WatermarkImage` 只处理 tight RGB24/RGBA 8-bit 缓冲；
  `Image::ImWatermark` 负责 stride、原地处理和自动分配目标。字符仅支持可打印 ASCII
  且小写按大写渲染，字体为内置点阵。

## 常见陷阱

- 不要提交构建与本地产物：`build*/`、`out/`、`Release/`、`.vs/`、`app_debug.log`、
  `resource/outImage/` 等。仓库根的 `.gitignore` 已覆盖这些路径，但仍要用 `git status`
  确认没有夹带生成物。
- 不要修改或“顺手格式化”子模块/第三方目录；不要提交子模块指针的无意变更。
- `ImageViewLib` 的 `/WX` 会让新警告变成错误；先本地构建再提交。
- 不要复用/混用不同生成器或架构的构建目录，也不要从旧 `/MD` 目录增量构建。
- UI 线程不要做文件 IO/解码等阻塞操作；沿用现有 job/异步模式。
- 修改 `_T()` 字符串时同步更新 `.lang`，否则中文界面回退为英文。
- 绿色包（`package_ImageViewApp_portable`）**不得**包含插件与插件许可证：`imagegl_plugin.dll`、
  `imagegl_plugin.lic`、`<app>/plugins` 由 `imagegl-plugin` 仓库独立发布（其 `package_imagegl_plugin`
  目标产出 `imagegl-plugin-<arch>-<version>.zip`）。不要给
  `cmake/package.cmake` 加回 `PLUGIN_DIR` 复制逻辑（脚本会 scrub 并 `FATAL_ERROR` 兜底）；
  `IMAGEVIEWER_PLUGIN_DLL` / `IMAGEVIEWER_PLUGIN_LICENSE` 只用于构建目录内本地自测。
  macOS 包同样 scrub `ImageViewer.app/Contents/MacOS/plugins` 与 `*.lic`，并用 ad-hoc
  `codesign` 签名 bundle 与 CLI 工具（无 Developer ID，不做公证）。

## 提交与协作

- 仅在用户明确要求时提交/推送；提交前检查 `git status`、`git diff`、`git log --oneline -10`。
- 提交时固定使用作者 `starsgreen <starsgreen@sina.com>`，不要改动全局 git 配置：
  ```bash
  git -c user.name=starsgreen -c user.email=starsgreen@sina.com commit -m "<message>"
  ```
- 提交信息用 Conventional Commits，英文短句，scope 可用模块名，例如：
  - `feat(compare): decode native formats via inline size/format controls in image view`
  - `fix(compare): preserve native controls for raw panes and align A/B rows`
  - `build(tinytiff): compile bundled TinyTIFF as inline static library`
- 一次提交聚焦一件事；不要提交无关格式化或生成物。
- 新写的说明/方案类文档默认只留在本地工作区：**未经用户明确指令，不要把新增文档推送到远端**。代码与代码强相关的同步更新（如 `AGENTS.md`、`README.md` 的改动）不在此列。

## 验证清单（改完代码后）

1. `cmake --build <build-dir> --config <cfg> --target ImageViewApp` 编译通过。
2. 改动核心库/编解码：构建并运行 `ImageViewTest`（`ctest` 或 `--gtest_filter`）。
3. 改 GUI：运行对应模式做一次基本交互验证（打开文件、切换视图/模式）。
4. 确认未引入新警告（`ImageViewLib` 为 `/WX`）。
5. `git diff` 复查，确保只包含预期改动、无生成物/密钥。

## 关键文件索引

- 顶层构建：`CMakeLists.txt`、`ImageViewApp/CMakeLists.txt`、`ImageViewLib/CMakeLists.txt`
- 编译/测试/风格：`doc/build-guide.md`、`doc/imageviewtest-guide.md`、`doc/CODING_STYLE.md`
- 核心 API：`doc/imageviewlib-api.md`；CLI：`doc/imageviewutils-guide.md`
- GUI：`ImageViewApp/app/app.{h,cpp}`、各模式 `*.cpp`、`compare.cpp`、`image_loader.cpp`
- 格式与探测：`ImageViewLib/image/imageformat.{h,cpp}`、`ImageViewLib/io/imageinfo.h`
- 国际化：`ImageViewApp/app/i18n.{h,cpp}`、`ImageViewApp/res/i18n_zh_CN.lang`
