# ImageViewer 用户使用说明书

> 项目整体介绍见 [imageviewer-overview.md](imageviewer-overview.md)。

> 适用程序：ImageViewApp（ImageViewer 图形界面）
> 适用版本：1.0.0（master 分支当前实现）
> 文档性质：面向最终用户的操作说明，内容以源码实际行为为准。
> 截图说明：本文以文字说明为主，仅对主要功能配图；截图文件位于仓库 `resource/res/` 目录。

## 目录

- [1. 产品概述](#1-产品概述)
- [2. 运行环境与启动](#2-运行环境与启动)
- [3. 界面总览](#3-界面总览)
- [4. 查看模式](#4-查看模式)
- [5. 对比模式](#5-对比模式)
- [6. 批量格式转换](#6-批量格式转换)
- [7. 批量缩放与其他批量处理](#7-批量缩放与其他批量处理)
- [8. 图像加速模式（超分、修复与 HDR）](#8-图像加速模式image-accelerate超分修复与-hdr)
- [9. 设置、语言、日志与性能](#9-设置语言日志与性能)
- [10. 快捷键与鼠标操作](#10-快捷键与鼠标操作)
- [11. 常见问题与注意事项](#11-常见问题与注意事项)
- [附录 A. 菜单结构](#附录-a-菜单结构)
- [附录 B. 运行时生成的文件](#附录-b-运行时生成的文件)
- [附录 C. 截图清单](#附录-c-截图清单)

---

## 1. 产品概述

ImageViewer 是一个基于 Dear ImGui + OpenGL 的桌面图像查看与处理工具，主要功能包括：

- 多窗口图像查看，支持缩放、平移、像素取色、十六进制查看和文件/EXIF 信息面板。
- 原始像素数据（YUV / RGB / Bayer 等）按指定宽高和格式加载，支持按帧拆分。
- 单张图像格式转换、去噪、去模糊与缩放，支持选择输出目录、文件名和目标格式。
- 批量格式转换、缩放、后处理、重命名与水印，带进度、结果列表和取消功能。
- 双图对比，提供二进制（hex）并排查看和 PSNR / MSE 指标。
- 中英文界面、最近文件列表、插件状态、性能统计和调试日志。

### 1.1 工作模式

| 模式 | 入口 | 用途 |
|------|------|------|
| 查看模式（Viewer Mode） | `Mode > Viewer Mode` | 打开并查看一张或多张图像 |
| 对比模式（Compare Mode） | `Mode > Compare Mode` | 并排比较两张文件的字节内容和质量指标 |
| 批量格式转换（Batch Format Trans） | `Batch > Batch Format Trans` | 批量转换目录中的图像格式 |
| 批量缩放（Batch Scale） | `Batch > Batch Scale` | 批量按 2x/4x 倍率缩放图像（可选 GPU 与后处理） |
| 批量后处理（Batch Post-process） | `Batch > Batch Post-process` | 批量去噪 + 锐化（imagegl 插件） |
| 批量重命名（Batch Rename） | `Batch > Batch Rename` | 按模板批量重命名 |
| 批量水印（Batch Watermark） | `Batch > Batch Watermark` | 批量叠加文字水印（优先 imagegl 插件，CPU 回退） |
| 图像加速超分（Upscale to 4K） | `Image Accelerate > Upscale to 4K` | 使用 Anime4K 将单张图像放大到 4K |
| 图像加速修复（Restore） | `Image Accelerate > Restore` | 使用 Anime4K Restore 对单张图像做同尺寸修复增强，输出新文件 |
| 图像加速 HDR（SDR to HDR） | `Image Accelerate > SDR to HDR` | 将单张 SDR 图像转换为 10-bit HDR10（PQ10）AVIF |
| 图像加速 HDR 反转（HDR to SDR） | `Image Accelerate > HDR to SDR` | 将 HDR 源图转换为 8-bit SDR 图片 |

模式切换不会关闭已经打开的图像窗口；切回查看模式后，原有窗口仍会保留。
批量转换、批量缩放、对比和图像加速模式（超分/修复/SDR to HDR/HDR to SDR）会占用主窗口的整个内容区域，
其面板会避开顶部主菜单栏，
因此在批量和对比模式下主菜单始终可用。查看模式下若图像窗口被最大化，会覆盖整个工作区，
此时主菜单可能被遮挡，按 `F11` 还原窗口后再操作主菜单。

GPU 相关模式与批量后处理依赖 imagegl 插件。绿色包不包含插件；插件缺失时这些菜单项置灰，
`Image Accelerate` 菜单会显示查找路径与失败原因，`Plugin` 菜单可查看每个插件的加载状态、版本、优先级与算子能力（多个插件可通过 `plugins/plugins.conf` 按算子优先级调度）。
批量水印始终可用：插件可用时优先走 `IVP_OP_WATERMARK`，否则自动使用 CPU 实现。

### 1.2 支持的图像格式

可读取的常规格式包括 jpg、JPEG、BMP、GIF、TIFF、TGA、PSD、WebP、PPM/PGM/PBM、
XBM/XPM、QOI、ICO/CUR、ICNS、DDS、KTX、HDR、SVG 等；HEIF/AVIF、RAW 相机格式是否
可用取决于编译时启用的第三方库。HEIC 当前仅支持读取，PSD 仅解码合成图。此外还支持
YUV、RGB、Bayer 等原始像素格式。

可写格式由构建配置决定，具体以“输出格式”下拉列表为准。常规格式通常可以直接
再次打开；YUV/RGB/Bayer 等原始格式没有文件头，再次打开时需要手动填写宽、高和格式。

---

## 2. 运行环境与启动

### 2.1 运行环境

- 操作系统：Windows 10/11（仓库同时支持 Linux 构建）。
- 显卡与驱动：需要支持 OpenGL 3.0 及以上。
- 默认窗口尺寸：1280 × 800，启用垂直同步（VSync）。
- 程序没有命令行参数，直接双击 `ImageViewApp.exe` 启动。

### 2.2 从源码构建（可选）

工具链要求、构建目标列表和各平台命令见 [编译指南](build-guide.md)。Windows 下最短流程：

```bash
git submodule update --init --recursive
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target ImageViewApp --parallel 8
```

构建完成后运行 `build/ImageViewApp/Release/ImageViewApp.exe`。使用
`package_ImageViewApp_portable` 目标可生成免安装压缩包，目标与产物说明见[编译目标](build-guide.md#构建目标)。
MSVC 构建使用静态 CRT，目标机无需安装 VC++ Redistributable。

### 2.3 首次启动

- 程序根据 Windows 系统界面语言自动选择中文或英文界面。
- 中文界面会尝试加载系统字体（微软雅黑、黑体、宋体）。如果系统中没有可用中文字体，
  中文可能显示为方框。
- `i18n_zh_CN.lang` 会先在可执行文件所在目录查找，再在当前工作目录查找。
  如果中文界面显示为英文键名，请把 `ImageViewApp/res/i18n_zh_CN.lang`
  复制到可执行文件旁边。
- 默认不打开任何图像，窗口中央为空白主界面。

---

## 3. 界面总览

主界面由以下部分组成：

1. **主菜单栏**：位于窗口顶部，包含 File、Settings、View、Mode、Batch、Image Accelerate、Debug、Help；批量、对比和图像加速模式下固定可见。
2. **工作区**：查看模式下显示多个图像窗口；对比/批量/超分模式下显示对应面板。
3. **通知提示（Toast）**：加载失败、转换完成等信息会以浮层提示显示。
4. **状态信息**：开启 FPS 显示后，菜单栏右侧显示帧率和帧耗时；开启性能统计后还会显示
   简短的性能摘要。

![主界面与工作区布局](../resource/res/main-window.JPG)

### 3.1 主菜单说明

| 菜单 | 菜单项 | 说明 |
|------|--------|------|
| File | Open | 打开文件对话框，可一次选择多个文件 |
| File | Save | 当前版本为占位项，点击不会保存 |
| File | Save As.. | 当前版本为占位项，点击无动作 |
| File | Recent Files | 最近打开的文件，最多 10 个；文件不存在时该项不可用 |
| File | Clear Recent Files | 清空最近文件列表，退出时写回磁盘 |
| File | Quit | 退出程序 |
| Settings | Background | 选择整体界面主题：Dark（暗色）/ Light（亮色）/ Classic（经典），立即生效并保存到 `appConfig.txt` |
| Settings | FontSize | 选择界面字号，可选 10–21 |
| Settings | Language | English / 中文，立即切换界面语言 |
| View | Perf Stats Window | 显示或隐藏性能统计窗口 |
| Mode | Viewer Mode | 切换到查看模式 |
| Mode | Compare Mode | 切换到对比模式 |
| Batch | Batch Format Trans | 切换到批量格式转换；使用 CPU |
| Batch | Batch Scale | 切换到批量缩放；CPU，可选 GPU（Anime4K）与后处理 |
| Batch | Batch Post-process | 切换到批量后处理；需要 imagegl 插件 |
| Batch | Batch Rename | 切换到批量重命名；使用 CPU，只改文件名 |
| Batch | Batch Watermark | 切换到批量水印；插件优先，CPU 回退 |
| Image Accelerate | Upscale to 4K | 切换到超分模式（Anime4K 放大到 4K）；需要插件与 `IVP_OP_SCALE` |
| Image Accelerate | Restore | 切换到修复模式（Anime4K Restore 同尺寸修复增强）；需要插件与 `IVP_OP_RESTORE` |
| Image Accelerate | SDR to HDR | 切换到 HDR 转换模式（SDR → 10-bit HDR10 AVIF）；需要插件与 `IVP_OP_SDR2HDR` |
| Image Accelerate | HDR to SDR | 切换到 HDR→SDR 转换模式（GPU 色调映射，输出 8-bit SDR 图片）；需要插件与 `IVP_OP_HDR2SDR` |
| Plugin | 插件列表 | 每个插件一个子菜单：加载状态、名称、版本、ABI/协议版本、沙箱 PID、能力位与逐项算子开关、路径、Reload |
| Debug | Show FPS | 在菜单栏右侧显示 FPS 和帧耗时 |
| Debug | Log to File | 仅调试构建可见，开启后写 `app_debug.log` |
| Help | About ImageViewer | 显示 Dear ImGui 版本、链接及配置/构建信息，可复制到剪贴板 |

注意事项：

- 菜单旁显示的 `Ctrl+O`、`Ctrl+S`、`Alt+F4` 目前只是提示文本，程序并没有绑定
  `Ctrl+O` / `Ctrl+S` 快捷键；`Alt+F4` 由操作系统负责关闭窗口。
- 图像窗口内真正可用的全局快捷键是 `F11` 和 `Ctrl+F`（最大化/还原），详见第 10 节。
- `Log to File` 只在 Debug 构建中出现；Release 构建没有该菜单项。
- 性能统计开关与 trace 导出开关位于 `View > Perf Stats Window` 打开的窗口内。
- 图像加速与批量后处理依赖 imagegl 插件；插件缺失或算子不可用时相应菜单项置灰，
  `Image Accelerate` 菜单顶部会显示插件查找路径与失败原因，并在插件未就绪时提供 `Reload image plugin`。
  批量水印不受此门控影响，插件不可用时自动使用 CPU 实现。
- 绿色包不包含插件与许可证；插件文件放在 `<程序目录>/plugins/imagegl/`。

### 3.2 关于窗口

`Help > About ImageViewer` 打开的是 Dear ImGui 的关于窗口，显示 ImGui 版本、官方链接
和许可证信息。勾选 `Config/Build Information` 后可展开配置/构建信息；点击
“Copy to clipboard（复制到剪贴板）”可把整段信息复制出来，便于反馈问题。

---

## 4. 查看模式

查看模式是默认模式，可同时打开多个图像窗口。每个窗口独立管理自己的图像、缩放状态、
控制面板、格式转换、去噪和缩放任务。

### 4.1 打开图像

可以通过以下方式打开图像：

1. `File > Open`，在文件对话框中选择一个或多个文件。
2. 把文件或目录直接拖入主窗口。
3. `File > Recent Files` 中选择最近打开过的文件。

行为说明：

- 文件对话框支持多选，选中的文件会各打开一个图像窗口。
- 拖入目录时，只会打开该目录第一层中能识别的图像文件，不会递归子目录。
- 同一个文件重复打开会被忽略，不会创建重复窗口。
- 最多同时打开 32 个图像窗口。达到上限后会弹出错误提示，新文件不会打开。
- 图像在后台异步加载，窗口标题会显示 `[Loading...]`，加载完成后自动显示。
- 加载失败会弹出 `Load failed: ...` 通知，并在窗口中显示默认占位图。
- 打开成功的文件会加入最近文件列表，列表在退出时保存到当前工作目录的
  `appConfig.txt`（`recent=` 键）。

### 4.2 原始像素文件的手动设置

对于没有文件头的原始数据（例如 `.yuv`、`.rgb`、`.bayer` 等），程序无法自动探测尺寸和格式。
此时会弹出模态对话框 **“Image settings required”**，提示需要手动设置。

操作步骤：

1. 在弹出的提示框中点击 `OK`（该按钮只关闭提示框，不会自动填写参数）。
2. 在图像窗口菜单栏右侧找到 `width`、`height` 和 `format` 三个输入控件。
3. 填写正确的宽度、高度，并选择与文件一致的像素格式。
4. 设置有效后，图像会自动开始加载。

如果尺寸与文件大小不匹配，会提示
`File size mismatch with expected image dimensions`，请核对宽高和格式。

### 4.3 图像窗口

每个图像窗口都有独立的标题栏和菜单栏：

- 标题格式为 `Image ID n :文件名`，加载中会附加 `[Loading...]`。
- `File` 之外，窗口菜单栏包含 `View`、`Window`、`Operation`，以及右侧的宽/高/格式设置。
- 新窗口按 30 像素的偏移层叠排列，避免完全重叠。
- 点击窗口右上角关闭按钮即可关闭该图像；关闭后释放对应的纹理和内存。
- 关闭窗口不会删除磁盘上的文件。

窗口菜单位置：

| 窗口菜单 | 菜单项 | 说明 |
|----------|--------|------|
| View | CtrlPanel | 显示/隐藏控制面板 |
| View | HexPanel | 显示/隐藏十六进制内存查看器 |
| View | InfoPanel | 显示/隐藏文件、像素与 EXIF 信息面板 |
| Window | MaxView（F11） | 最大化/还原当前窗口 |
| Operation | Format Trans | 打开该图像的格式转换窗口 |
| Operation | Denoise | 打开该图像的去噪窗口（均值/中值/高斯，CPU） |
| Operation | Deblur... | 打开该图像的去模糊窗口（Anime4K，需插件） |
| Operation | Scale | 打开该图像的缩放窗口（2x/4x/1/2x/1/4x） |
| Operation | Split Frames... | 打开帧拆分窗口（原生多帧原始像素） |

最大化行为：

- 按 `F11` 或 `Ctrl+F` 切换最大化/还原。
- 最大化时窗口填满主窗口工作区并隐藏标题栏/边框，这不是操作系统级的全屏。
- 最大化时会保存原位置和大小，还原后恢复。
- 当前实现中，`F11` / `Ctrl+F` 会对所有已打开的图像窗口同时生效，而不是只作用于
  最后点击的窗口。

![图像窗口与窗口菜单](../resource/res/image-window.JPG)

多个图像窗口叠放打开:

![多图像窗口](../resource/res/image-multi-open.JPG)

### 4.4 缩放、平移、取色与控制面板

在图像显示区域中：

- **滚轮**：以鼠标位置为中心缩放图像。
- **鼠标左键拖拽**：平移图像（需要启用缩放/平移）。
- **Shift + 鼠标左键**：在图像上按住时显示像素检查信息，包括像素坐标和颜色值。
- 缩放和平移状态由每个窗口独立保存。

通过 `View > CtrlPanel` 打开控制面板，可进行以下操作：

- `Enable Zoom/Pan`：启用或禁用缩放和平移。
- `Maintain Aspect Ratio`：缩放时保持宽高比。
- `Reset Zoom/Pan`：恢复 100% 缩放并清除平移。
- 查看纹理尺寸、显示尺寸、缩放百分比、平移偏移和鼠标位置。

控制面板是独立 ImGui 窗口，可直接点击标题栏关闭按钮隐藏；关闭后
`View > CtrlPanel` 的勾选状态会同步取消，再次勾选即可重新显示。

### 4.5 十六进制查看（HexPanel）

`View > HexPanel` 打开该图像解码后像素数据的内存编辑器。

- 显示的是解码后的像素缓冲区，不是原始压缩文件字节。
- 只有在图像成功解码后才会显示内容；加载中或加载失败时不显示。
- 可用于检查像素排列、通道顺序和原始数值。
- 可直接点击标题栏关闭按钮隐藏；关闭后 `View > HexPanel` 的勾选状态会同步取消。

### 4.6 单张图像格式转换（Format Trans）

在图像窗口菜单中选择 `Operation > Format Trans`，会打开该图像专属的转换窗口。

窗口内容分为三部分：

1. **Source（源信息）**：文件名、尺寸、格式、通道数、文件大小。
2. **Output Settings（输出设置）**：
   - `Format`：目标格式，只能选择当前构建支持写入的格式。
   - `Directory`：输出目录，可直接输入或点击 `Browse` 选择。
   - `File name`：输出文件名，默认根据源文件名和目标扩展名自动生成。
   - `Final path`：最终输出路径预览；路径非法时会显示红色错误信息。
3. **Result（结果）**：转换进度、成功/失败状态和输出文件信息。

首次打开时默认输出到源文件所在目录；目标格式优先沿用源格式（若可写），否则默认 jpg。

操作步骤：

1. 选择目标 `Format`。
2. 确认或修改输出目录和文件名。
3. 点击 `Image Trans` 开始转换。
4. 转换过程中可点击 `Cancel` 取消。
5. 成功后可以：
   - `Copy Path`：复制输出路径到剪贴板。
   - `Open Result`：在查看模式中打开输出文件（原始格式不可直接打开）。
   - `Open Folder`：在系统文件管理器中打开输出目录。

注意事项：

- 输出路径不能与源文件路径相同。
- 输出目录必须存在，文件名不能为空。
- 如果目标格式是 YUV/RGB/Bayer 等原始格式，`Open Result` 不可用，需要回到查看模式
  手动填写宽高和格式后再打开。
- 当前版本的转换窗口没有质量/压缩参数，编码使用各格式的默认设置。
- 转换完成后再修改格式、路径或源图尺寸，结果区会提示
  `Settings changed since last conversion`，表示当前结果已过期。

![格式转换窗口](../resource/res/image-fmttrans.JPG)

### 4.7 单张图像去噪（Denoise）

在图像窗口菜单中选择 `Operation > Denoise`，打开该图像专属的去噪窗口。

窗口内容：

1. **Source（源信息）**：文件名、尺寸、格式、通道数。
2. **Denoise Settings（去噪设置）**：
   - `Algorithm`：`Average`（均值）、`Median`（中值）、`Gaussian`（高斯）；
   - `Output Format`：目标格式，默认 `Same as source`；
   - `Directory`：输出目录，默认为源文件所在目录；
   - `Output`：最终输出路径预览。
3. **Result（结果）**：进度、成功/失败状态、输出路径以及复制/打开操作。

操作步骤：

1. 选择去噪算法和目标格式。
2. 确认输出目录。
3. 点击 `Start Denoise` 开始；运行中可点击 `Cancel` 取消。
4. 完成后输出文件名为 `<名称>_denoise.<扩展名>`。

说明：去噪始终使用 CPU 滤波器，均值/中值/高斯均不受版本或图像尺寸影响。关闭窗口不会中断已经开始的
去噪任务，完成时仍会弹出通知。

### 4.8 单张图像缩放（Scale）

在图像窗口菜单中选择 `Operation > Scale`，打开该图像专属的缩放窗口。

窗口内容：

1. **Source（源信息）**：文件名、尺寸、格式、通道数。
2. **Scale Settings（缩放设置）**：
   - `Factor`：`2x`、`4x`、`1/2x`、`1/4x`；
   - `Target Size`：按倍率计算出的目标宽高，超过上限时提示
     `Output size exceeds the limit`；
   - `Output Format`：目标格式，默认 `Same as source`；
   - `Directory`：输出目录，默认为源文件所在目录；
   - `Output`：最终输出路径预览。
3. **Result（结果）**：进度、成功/失败状态、输出路径以及复制/打开操作。

操作步骤：

1. 选择缩放倍率，确认 `Target Size` 有效。
2. 选择目标格式和输出目录。
3. 点击 `Start Scale` 开始；运行中可点击 `Cancel` 取消。
4. 输出文件后缀：`2x` → `_x2`、`4x` → `_x4`、`1/2x` → `_half`、
   `1/4x` → `_quarter`，例如 `<名称>_x2.<扩展名>`。

说明：底层调用 `Image::ImScale`，始终使用 CPU 双三次插值。
关闭窗口不会中断任务。

### 4.9 单张图像去模糊（Deblur）

在图像窗口菜单中选择 `Operation > Deblur...`。

窗口内容：

1. **Source**：文件名、尺寸、格式、位深。
2. **Deblur Settings**：
   - `Mode`：`Original`（Sobel 梯度 + 多项式细化，默认）或 `DoG`（高斯差分）；
   - `Output Format`：默认 `Same as source`；
   - `Directory`：默认源文件目录；
   - `Output`：输出路径预览。
3. **Result**：进度、成功/失败状态与输出路径。

说明：

- 去模糊由 imagegl 插件执行，没有 CPU 回退。插件或 `IVP_OP_DEBLUR` 不可用时窗口顶部显示
  `Deblur is not available` 与具体原因，`Start` 保持禁用。
- 输出尺寸不变，文件名后缀 `_deblur`。

### 4.10 帧拆分（Split Frames）

在图像窗口菜单中选择 `Operation > Split Frames...`，把一个多帧原始像素文件拆成多个单帧文件。

窗口内容：

1. **Source**：当前文件、宽、高、格式、单帧字节数、帧数与文件总大小。
2. **Split Settings**：
   - `File Name`：命名模板，默认 `{name}_{index}`；
   - `Start Index`：起始序号（默认 1）；
   - `Index Width`：序号位宽（默认 4）；
   - `Skip existing files`：跳过已存在的输出文件；
   - `Directory`：输出目录，默认源文件目录。
3. **Result**：逐帧表格（`Frame`、`Output File`、`Result`）与进度。

限制：

- 只对原生像素格式生效，普通图片不会显示可拆分状态；
- 文件大小必须是单帧字节数的整数倍，否则提示
  `File size is not a multiple of one frame`；
- 拆分按字节区间复制，不重新编码。

### 4.11 信息面板（InfoPanel）

`View > InfoPanel` 显示当前窗口的文件与元数据：

- **File**：路径、文件名、大小、修改时间、格式；
- **Image**：宽、高、通道数、有效位深、stride、色彩空间、是否原生格式；
- **EXIF**：相机厂商/型号、镜头、曝光时间、光圈、ISO、焦距、拍摄时间、方向、色彩空间、GPS；
  无元数据时显示 `No EXIF data`。

元数据由加载线程通过 `Image::ImReadMetaData` 解析，不阻塞 UI；原始像素文件只显示文件与像素信息。

---

## 5. 对比模式

### 5.1 进入与退出

- 通过 `Mode > Compare Mode` 进入对比模式。
- 对比模式使用主窗口工作区，顶部主菜单仍然可用。
- 点击对比窗口右上角关闭按钮，会退出对比模式并回到查看模式。
- 通过 `Mode > Viewer Mode` 也可以离开对比模式。

### 5.2 对比标签页

- 每个标签页标题为 `Compare N`。
- 标签栏可拖动重新排序。
- 点击标签栏右侧的 `+` 新建一个对比标签页。
- 点击标签上的关闭按钮可关闭该标签页；关闭最后一个标签页后会自动新建一个空白标签页。

### 5.3 选择 A/B 文件

每个标签页包含 A、B 两个文件槽位：

- 点击 `Open A...` 选择图像 A，点击 `Open B...` 选择图像 B。
- 路径框为只读，鼠标悬停可查看完整路径。
- 选择文件后会自动加载并计算结果；点击 `Recompute` 可强制重新加载和计算。
- 勾选 `Sync scroll` 后，两侧十六进制视图的垂直滚动会同步。
- 状态文字会显示“选择两张图像进行比较”或“结果在下方”。

拖拽文件到对比区域：

- 一次拖入两个或更多文件时，前两个分别填入 A 和 B。
- 只拖入一个文件时，文件会填入鼠标所在的一侧；鼠标不在任一侧时，按左/右半区判断。
- 对比模式只接受文件，不接受目录。

### 5.4 十六进制视图与 PSNR/MSE/MD5

对比模式的主体是左右并排的十六进制视图：

- 左侧为 A，右侧为 B，显示的是文件的原始字节，不是解码后的像素。
- 即使图像无法解码，只要文件可读取，仍可进行二进制对比。

底部状态行显示：

- `PSNR: 计算中...`：正在计算。
- `PSNR: xx.xx dB (MSE ...) A:宽x高 B:宽x高`：计算成功。
- `PSNR: -`：尚未选择完整的两张图。
- `PSNR: N/A (...)`：无法计算，原因会在括号中说明，例如：
  - 图像无法解码（仍可查看十六进制）；
  - 两张图尺寸不同；
  - 像素位深不受支持。
- 上述 PSNR 信息与 `MD5 A: <32位十六进制>`、`MD5 B: <32位十六进制>` 全部显示在同一行；文件读取失败时显示 `MD5: N/A`。

MD5 基于磁盘上的原始文件字节，因此可以直接判断两个文件是否完全一致，即使图像无法解码也不影响 MD5 显示。

![对比模式与 PSNR/MSE 结果](../resource/res/image-compare.JPG)

---

## 6. 批量格式转换

通过 `Batch > Batch Format Trans` 进入批量格式转换模式。该模式会显示
完整的批量转换面板。文件扫描在点击按钮时同步完成，逐个文件的转换在后台线程执行，
转换期间界面保持可响应。

> 批量格式转换始终使用 CPU。

### 6.1 源文件设置（Src Settings）

源设置使用标签页区分输入类型：

- `JPEG`
- `jpg`
- `TIFF`
- `WebP`
- `YUV/RGB`

每个标签页都包含：

- `Input Directory`：输入目录，可直接输入或点击 `Browse` 选择。
- 右上角的 `(?)` 提示当前标签页会扫描哪些扩展名。

`YUV/RGB` 标签额外提供：

- `width`、`height`：原始像素文件的宽高。
- `format`：像素格式下拉框。
- 用于没有文件头的 YUV/RGB/Bayer 等原始数据；普通图像也可以在该标签下选择对应格式。

### 6.2 输出设置（Dst Settings）

- `Output Directory`：输出目录，必须已存在。
- `Output Format`：目标格式，只列出当前构建可写的格式。

输出文件命名规则：

```text
<原文件名>.<目标格式扩展名>
```

例如 `photo.jpg` 转为 PNG，默认输出为 `photo.png`。如果输出目录中已有同名文件，
程序会直接覆盖，不会询问。

### 6.3 扫描与转换

操作按钮位于 `Dir Operation`：

1. `Scan Files`：扫描输入目录，生成待转换文件列表和目标路径。
2. `Start Convert`：开始批量转换。
3. `Cancel`：仅在转换运行时出现，用于请求停止；当前正在处理的文件会完成后再停止。

重要规则：

- 必须先 `Scan Files`，否则文件列表为空，`Start Convert` 不会执行任何操作。
- 扫描只处理输入目录第一层中扩展名匹配的文件，不递归子目录。
- 扫描结果是在点击 `Scan Files` 时生成的快照。**修改输入目录、输入格式、输出目录或
  输出格式后，必须重新扫描**，否则会使用旧的源文件列表和旧的目标路径。
- 批量转换不校验目录是否存在；输出目录无效时，每个文件都会转换失败。
- 当前版本没有质量、压缩级别等编码参数，使用各格式默认设置。

### 6.4 结果列表

`Transfer Result` 表格包含三列：

| 列 | 内容 |
|----|------|
| Src | 源文件完整路径 |
| Dst | 目标文件完整路径 |
| Result | `Pending` / `Success` / `Failed` |

表格支持滚动、列宽调整、列顺序调整和隐藏列。批量转换的失败原因不会显示在表格中；
如需逐条排查，可先单独打开源文件，用图像窗口的 `Operation > Format Trans` 转换一次。

![批量格式转换面板与结果](../resource/res/image-batch-fmttrans.JPG)

---

## 7. 批量缩放与其他批量处理

通过 `Batch > Batch Scale` 进入批量缩放模式。

> 批量缩放始终使用 CPU。

### 7.1 源文件设置（Src Settings）

与批量转换相同，提供 `JPEG`、`PNG`、`TIFF`、`WebP`、`YUV/RGB` 五个标签页：

- 每个标签页包含 `Input Directory` 和 `Browse`。
- `YUV/RGB` 标签额外提供 `Width`、`Height` 和 `Format`。
- 原始格式下拉框只列出可作为原始输入处理的格式。

### 7.2 缩放设置（Scale Settings）

| 控件 | 说明 |
|------|------|
| Factor | 缩放倍率：`2x`、`4x`（放大）、`1/2x`、`1/4x`（缩小） |
| Interpolation | 插值方式：Nearest（最近邻）、Bilinear（双线性）、Bicubic（双三次） |
| Use GPU (Anime4K) | 勾选后由 imagegl 插件做 GPU 缩放；插件不可用时提示 `Anime4K is not available` |
| Post-process > After scaling | 缩放后追加一次插件处理：`Denoise`（`Off` / `Bilateral - Mean` / `Median` / `Mode`）与 `Sharpen`（`Off` / `Deblur - Original` / `Deblur - DoG`） |

缩放规则：

- 所有图像按选定倍率缩放，**保持宽高比，不裁剪**。
- 仅提供固定倍率，不支持自定义目标宽高。
- 原始像素格式缩放后，宽高会按格式要求对齐（例如 YUV 偶数对齐、平铺格式块对齐），
  因此最终尺寸可能与精确倍率略有差异。
- 若某张图像按倍率计算后的尺寸超过 16384 像素，该文件会失败并显示
  `Output size exceeds the limit`。

### 7.3 输出与执行

- `Output Directory`：输出目录，必须已存在。
- 输出命名固定为：

```text
<原文件名>_scaled.<原扩展名>
```

例如 `photo.jpg` 输出为 `photo_scaled.jpg`。输出格式与输入格式相同，批量缩放不提供
单独的输出格式选择。

操作按钮：

1. `Scan Files`：扫描匹配文件并生成输出路径。
2. `Start Scale`：开始缩放；只有扫描结果仍匹配当前设置时才可用。
3. `Cancel`：运行中出现，用于停止批处理。

扫描与设置的关系：

- 修改输入目录、输出目录、输入格式或原始像素宽高后，需要重新 `Scan Files`，
  否则会提示 `Settings changed. Scan Files again before starting.`。
- 修改倍率或插值方式不需要重新扫描，下一次 `Start Scale` 会使用新参数。

扫描提示信息：

- `Input directory does not exist.`：输入目录不存在。
- `Output directory does not exist.`：输出目录不存在。
- `No matching files found.`：没有找到匹配扩展名的文件。
- `Scan Files first.`：尚未扫描。
- `Output size exceeds the limit`：按倍率计算后的输出尺寸超过 16384 像素。

### 7.4 结果列表

`Scale Result` 表格包含四列：

| 列 | 内容 |
|----|------|
| Src | 源文件完整路径 |
| Dst | 输出文件完整路径 |
| Result | `Pending` / `Success` / `Failed` |
| Message | 失败原因或空 |

进度条下方显示 `当前/总数 Success: n Failed: n`。

![批量缩放面板与结果](../resource/res/image-batch-scale.JPG)

### 7.5 批量后处理（Batch Post-process）

入口：`Batch > Batch Post-process`。一次插件调用内完成“双边去噪 → 锐化”，尺寸不变。

面板分区：

1. **Input Directory** 与 `Src Settings` 标签页（`JPEG`、`PNG`、`TIFF`、`WebP`、`YUV/RGB`）；
2. **Post Settings**：`Denoise`（`Off` / `Bilateral - Mean` / `Median` / `Mode`）与
   `Sharpen`（`Off` / `Deblur - Original` / `Deblur - DoG`），两级都选 `Off` 时提示
   `Select at least one stage (denoise or sharpen).`；
3. **Dst Settings**：`Output Directory`，命名规则 `<name>_post.<original extension>`；
4. **Dir Operation**：`Scan Files`、`Start Post-process`、`Cancel`；
5. **Post-process Result**：`Src`、`Dst`、`Result`、`Message` 与成功/失败计数。

插件缺失或 `IVP_OP_POSTPROCESS` 不可用时提示 `Post-process requires the imagegl plugin`，
开始按钮禁用；没有 CPU 回退。

### 7.6 批量重命名（Batch Rename）

入口：`Batch > Batch Rename`。只改文件名，不移动目录、不改文件内容。

面板分区：

1. **Input Directory** 与 `File Filter`（`Images` / `All Files`）；
2. **Rename Settings**：`Name Template`（`{name}`、`{index}`，默认 `{name}_{index}`）、
   `Start Index`、`Number Width`、`Conflict Policy`（`Skip Conflicts` / `Auto Number`）、
   `Example` 实时示例；
3. **Dir Operation**：`Scan Files`、`Confirm Rename`、`Start Rename`、`Cancel`；
4. **Rename Result**：`New Name`、`Result`、`Message`，并显示成功/失败/跳过计数。

执行前结果表会把每项预览为 `Ready`、`Unchanged`、`Conflict`、`Invalid`；存在 `Invalid`
时不能开始。确认页会提示 **This operation cannot be undone.**，取消后状态标记 `Cancelled`。

### 7.7 批量水印（Batch Watermark）

入口：`Batch > Batch Watermark`。整目录叠加同一段 ASCII 文字水印。

面板分区：

1. **Input Directory**：扫描该目录所有受支持图片；
2. **Watermark Settings**：`Watermark Text`（可打印 ASCII，小写按大写渲染）、
   `Font Pixel Height`、`Color`、`Opacity`、`Height Ratio`、`Center X`、`Center Y`、
   `Rotation`、`Tile` 与 `Tile Spacing`；
3. **Dst Settings**：`Output Directory` 与 `Output Format`（`Same as source` 或指定格式），
   命名规则 `<name>_watermarked.<extension>`；
4. **Dir Operation**：`Scan Files`、`Start Watermark`、`Cancel`；
5. **Watermark Result**：`Src`、`Dst`、`Result`、`Message` 与成功/失败计数。

水印引擎优先使用 imagegl 插件的 `IVP_OP_WATERMARK`。插件不可用时自动回退 CPU：
此时 `Font Pixel Height` 置灰，文字大小由 `Height Ratio` 决定，界面显示
`CPU watermark fallback active.`。CPU 路径仅支持 RGB24/RGBA 8-bit 源图，其他格式会
先转换为 RGBA 再写入目标格式。

---

## 8. 图像加速模式（Image Accelerate，超分、修复与 HDR）

`Image Accelerate` 菜单提供四个单图 GPU 处理功能，均通过 imagegl 插件执行（绿色包不含插件）：

- `Upscale to 4K`：超分面板，将**单张**图像通过 Anime4K GPU 流水线放大并适配到
  4K（3840×2160）边界内，走插件算子 `IVP_OP_SCALE`，不使用 CPU 的 `ImScale`。
- `Restore`：修复面板，使用 Anime4K Restore 系列 shader 对**单张**图像做
  **同尺寸**修复增强（减轻压缩伪影、模糊等），走 `IVP_OP_RESTORE`，不改变图像尺寸。
- `SDR to HDR`：HDR 面板，使用 BT.709 → BT.2020 色彩转换与 PQ（ST 2084）编码，
  将**单张** SDR 图像转换为 10-bit HDR10（PQ10）AVIF，走 `IVP_OP_SDR2HDR` 与
  `HeifWriteHdrAvif`。
- `HDR to SDR`：HDR 反转面板，读取 Radiance `.hdr` 或 10/12-bit PQ/HLG 的
  HEIF/HEIC/AVIF，使用 GPU 色调映射输出 8-bit SDR 图片，走 `IVP_OP_HDR2SDR`。

插件查找顺序为 `<exe>/plugins/imagegl/` → `<exe>/plugins/` → `<exe>/`。插件未就绪时
`Image Accelerate` 菜单顶部显示失败原因和 `Reload image plugin`，`Plugin` 菜单可查看
每个插件的状态、版本、PID 与算子能力。

### 8.1 超分面板布局

超分面板占据主窗口整个内容区域，控件从上到下依次为：

1. **Input（输入）**：`Input Image` 文本框 + `Browse` 选择图像文件。
2. **Source（源信息）**：选择文件后显示探测到的 `源: 宽 x 高 (格式)` 和
   `目标尺寸: 宽 x 高`（按 4K 边界等比计算）。
3. **Super Resolution（超分设置）**：`Preset` 下拉选择 Anime4K 预设
   （`hq-a` / `hq-b` / `hq-c` / `hq-d` / `fast-a` / `fast-b` / `fast-c` / `fast-d`，默认 `hq-a`）。
4. **Dst Settings（输出设置）**：`Output Directory`（留空则输出到源图所在目录）、
   `Output Format`（默认 `Same as source` 与原图相同）、GPU 纹理预算（MB）。
5. **Dir Operation（操作）**：`Start Upscale` 开始、运行中显示 `Cancel` 和进度。
6. **Upscale Result（结果）**：成功时显示输出尺寸（标注 Anime4K / 双三次回退）和
   输出文件路径；失败时显示错误原因。

### 8.2 放大规则

- 目标尺寸按源图宽高比等比适配到 3840×2160 边界内（如 1440×1080 → 2880×2160，
  1080p 图像正好得到 3840×2160）。
- Anime4K 流水线支持 2 倍和 4 倍放大：目标小于 2 倍时（源图大于约 1080p），
  面板会提示 `CPU bicubic fallback`，使用 CPU 双三次插值适配到 4K，结果中标注
  回退方式。
- 输出文件名为 `<名称>_4k.<原扩展名>`，输出位置为所选输出目录（留空时与源图相同）。
- 仅支持带文件头的常规图像格式（JPEG、jpg、TIFF、WebP、BMP 等）；原始像素格式
  （YUV/RGB）没有文件头，暂不支持，请先在查看模式下手动标注尺寸后再转换。

### 8.3 预设选择

| 预设 | 说明 |
|------|------|
| `hq-a` / `hq-b` / `hq-c` | 高质量链，含 Restore CNN 大模型，速度较慢、效果最好 |
| `hq-d` | 高质量"放大+降噪"链，首级使用 Upscale+Denoise CNN UL 模型，适合噪声较大的源图 |
| `fast-a` / `fast-b` / `fast-c` | 快速链，使用中等模型，速度更快 |
| `fast-d` | 最快的"放大+降噪"链，首级使用 Upscale+Denoise CNN S 模型 |

Anime4K 需要 OpenGL 3.3 及以上环境；不可用时面板会提示
`Anime4K is not available`，此时仅小于 1080p 的源图仍可用双三次回退处理。

![超分面板](../resource/res/image-superres.JPG)

### 8.4 修复面板（Restore）

通过菜单 `Image Accelerate > Restore` 进入修复面板。面板占据主窗口整个内容区域，
控件从上到下依次为：

1. **Input（输入）**：`Input Image` 文本框 + `Browse` 选择图像文件。
2. **Source（源信息）**：选择文件后显示探测到的 `源: 宽 x 高 (格式)` 和
   `输出尺寸: 宽 x 高`（与源图相同，修复不改变尺寸）。
3. **Restore Settings（修复设置）**：
   - `Preset`：修复档位，`Restore CNN VL (quality)`（默认，hq-a 预设同款修复档）、
     `Restore CNN L`、`Restore CNN M (fast)`、`Restore CNN Soft VL`、
     `Restore CNN Soft M`、`Restore GAN UL`；CNN 越大效果越好但越慢，
     Soft 系列效果更柔和，GAN 系列锐度更高。
   - `Texture Budget (MB)`：GPU 中间纹理预算，0 表示使用库默认值。
4. **Dst Settings（输出设置）**：`Output Directory`（留空则输出到源图所在目录）、
   `Output Format`（默认 `Same as source` 与原图相同）。
5. **Dir Operation（操作）**：`Start Restore` 开始、运行中显示 `Cancel` 和进度。
6. **Restore Result（结果）**：成功时显示输出尺寸和输出文件路径；失败时显示错误原因。

修复规则：

- 输出文件名为 `<名称>_restore.<原扩展名>`（选择了输出格式则为对应扩展名），
  输出位置为所选输出目录（留空时与源图相同）。
- 仅支持带文件头的常规图像格式（JPEG、jpg、TIFF、WebP、BMP 等）；原始像素格式
  （YUV/RGB）没有文件头，暂不支持，请先在查看模式下手动标注尺寸后另存为
  常规格式。
- 修复为纯 GPU 操作，没有 CPU 回退：OpenGL 3.3 不可用或 Anime4K 资源缺失时
  `Start Restore` 被禁用并提示 `Anime4K is not available`。

### 8.5 HDR 面板（SDR to HDR）

通过菜单 `Image Accelerate > SDR to HDR` 进入 HDR 转换面板。面板占据主窗口整个
内容区域，控件从上到下依次为：

1. **Input（输入）**：`Input Image` 文本框 + `Browse` 选择图像文件。
2. **Source（源信息）**：选择文件后显示探测到的 `源: 宽 x 高 (格式)` 和
   `输出尺寸: 宽 x 高`（HDR 转换不改变尺寸）。
3. **HDR Settings（HDR 设置）**：
   - `SDR White (nits)`：SDR 白点参考亮度，默认 100。
   - `Diffuse White (nits)`：漫反射白亮度，默认 203。
   - `Peak Brightness (nits)`：目标峰值亮度，默认 1000，同时写入 AVIF 母版信息。
   - `Highlight Knee` / `Highlight Gamma`：高光压缩拐点与伽马，默认 0.90 / 2.00。
   - `Quality`：AVIF 编码质量（0–100），默认 90。
   - `Encoder Speed`：AV1 编码速度（0–9，越大越快），默认 6。
4. **Dst Settings（输出设置）**：`Output Directory`（留空则输出到源图所在目录）；
   输出格式固定为 `AVIF (HDR10)`，面板会预览最终输出路径。
5. **Dir Operation（操作）**：`Start SDR to HDR` 开始、运行中显示 `Cancel` 和进度。
6. **HDR Result（结果）**：成功时显示输出尺寸、峰值亮度和输出文件路径；失败时
   显示错误原因。

HDR 转换规则：

- 输出文件名为 `<名称>_hdr.avif`，固定为 10-bit HDR10 AVIF（BT.2020/PQ、全范围），
  并写入 ST 2086 母版显示信息。
- 仅支持带文件头的常规图像格式（JPEG、png、TIFF、WebP、BMP 等）；原始像素格式
  （YUV/RGB）没有文件头，暂不支持。
- 转换为纯 GPU 操作，没有 CPU 回退：OpenGL 3.3 不可用或构建时未启用 libheif /
  AV1 编码器时，`Start SDR to HDR` 被禁用并给出对应提示。

### 8.6 HDR to SDR 面板

通过菜单 `Image Accelerate > HDR to SDR` 进入 HDR→SDR 转换面板。面板占据主窗口整个
内容区域，控件从上到下依次为：

1. **Input（输入）**：`Input Image` 文本框 + `Browse` 选择图像文件，文件对话框只列出
   `.hdr`、`.heif`、`.heic`、`.avif`。
2. **Source（源信息）**：选择文件后显示 `Source: 宽 x 高 (格式)` 和
   `Output Size: 宽 x 高`（转换不改变尺寸）；输入不是 HDR 源时显示错误提示。
3. **Tone Mapping（色调映射）**：
   - `Tone Mapping Operator`：`BT.2390`（默认）、`Reinhard`、`None`。
   - `Target Nits`：SDR 目标亮度，默认 100，范围 1–10000。
   - `Source Peak (0 = auto)`：源峰值亮度，默认 0；0 表示自动读取 HEIF/AVIF
     元数据或由 GPU 测量内容峰值。
   - `Exposure (EV)`：曝光补偿，范围 -5–5 stops，默认 0。
4. **Dst Settings（输出设置）**：`Output Directory`（留空则输出到源图所在目录）、
   `Output Format`（默认 `PNG`，也可选择当前构建支持的其他可写常规格式）。
   面板会预览最终输出路径，文件名带 `_sdr` 后缀。
5. **Dir Operation（操作）**：`Start HDR to SDR` 开始、运行中显示 `Cancel` 和进度。
6. **SDR Result（结果）**：成功时显示输出尺寸、源峰值亮度和输出文件路径；失败时
   显示错误原因。

HDR→SDR 转换规则：

- 输入仅支持 Radiance `.hdr`（线性浮点）以及 10/12-bit PQ/HLG 的 HEIF/HEIC/AVIF。
  普通 8-bit HEIF/AVIF 或 SDR 图像会被拒绝，并提示 `HDR source is not PQ or HLG`。
- 输出为 8-bit RGBA SDR 图片，默认 PNG；文件名为 `<名称>_sdr.<扩展名>`，输出位置为
  所选输出目录（留空时与源图相同）。
- 转换为纯 GPU 操作，没有 CPU 回退：OpenGL 3.3 或 tone mapping shader 不可用时，
  面板显示 `HDR to SDR conversion is not available`，`Start HDR to SDR` 被禁用。
- Radiance `.hdr` 按线性光处理，1.0 视为漫反射白（100 nits）；HEIF/AVIF 按 PQ 或 HLG
  传递函数处理，并在源为 BT.2020 时自动转换到 BT.709。

---

## 9. 设置、语言、日志与性能

### 9.1 界面字号

`Settings > FontSize` 提供 10–21 的字号选择。选择后立即按比例调整全局字体和控件尺寸。

注意：

- 字号没有持久化，重启后恢复默认大小。
- 字号过大时部分面板可能需要更多空间，建议在批量模式下适当放大主窗口。

### 9.2 界面语言

`Settings > Language` 可在 `English` 和 `中文` 之间切换：

- 启动时根据 Windows 系统界面语言自动选择。
- 切换立即生效，不需要重启。
- 语言选择本身不会保存到配置文件，下次启动仍按系统语言重新判断。
- 中文语言文件 `i18n_zh_CN.lang` 需放在可执行文件目录或当前工作目录。
- 部分专有名词（如 JPEG、PNG、Perf Stats）可能保持英文，这是正常现象。

### 9.3 背景设置

`Settings > Background` 提供三档整体界面主题：

| 主题 | 说明 |
|------|------|
| Dark（暗色） | 默认主题，与旧版本外观一致 |
| Light（亮色） | 亮色主题，适合明亮环境 |
| Classic（经典） | ImGui 经典主题 |

- 选择后立即生效，同时影响菜单、面板窗口和工作区底色。
- 当前主题会打勾标记。
- 主题选择保存到当前工作目录的 `appConfig.txt`（`theme=` 键），重启后自动恢复；
  删除该文件会回退到默认 Dark 主题。
- 该文件同时保存最近文件列表（`recent=` 键），与主题设置合并为同一份配置。
- 旧版本的 `recentFiles.txt` 会在首次退出时自动迁移到 `appConfig.txt` 并删除。

### 9.4 FPS 与性能统计

`Debug` 菜单提供 `Show FPS` 与 `Log to File`（仅 Debug 构建）。

性能统计与 trace 导出在 `View > Perf Stats Window` 打开的窗口中操作：

| 控件 | 作用 |
|------|------|
| Enable Perf Stats | 开启/关闭性能统计 |
| Export to File | 开始/停止记录 Chrome/Perfetto trace，输出当前工作目录下的 `perf_trace.json` |
| Reset | 清空已记录的事件并重置序号（不影响 trace 记录） |

只要 `Enable Perf Stats` 或 `Export to File` 任一开启，每次计时都会记录为一条事件。
窗口下方的表格按时间顺序展示最近的事件：

| 列 | 含义 |
|----|------|
| Index | 事件序号，从 1 开始递增，`Reset` 后归零 |
| Name | 计时槽位名称 |
| Start | 开始时间（本地墙钟 `HH:MM:SS.mmm`） |
| End | 结束时间（本地墙钟 `HH:MM:SS.mmm`） |
| Duration (ms) | 耗时（毫秒） |

事件缓冲最多保留最近 4096 条，窗口展示其中最近 512 条；超出容量时丢弃最旧的记录。
手动 `PerfTraceBegin/End/X` 标记只写入 trace 文件，不会出现在事件列表中。关闭窗口
不会停止已开启的统计或 trace；重新打开窗口即可关闭。窗口内容由当前构建的性能统计
模块提供，主要用于开发排查。

### 9.5 日志

- 库内部日志默认被设置为不输出（`LOG_OUTPUT_NONE`）。
- Debug 构建中勾选 `Debug > Log to File` 后，日志写入当前工作目录的
  `app_debug.log`。
- Release 构建不显示 `Log to File`，因此不会生成该日志。
- 性能跟踪文件 `perf_trace.json` 也写入当前工作目录。

### 9.6 环境变量

启动时会读取以下环境变量，可用于自动化或性能分析：

| 变量 | 作用 |
|------|------|
| `PERF_STAT=1` | 启动时开启性能统计 |
| `PERF_TRACE=1` | 启动时记录性能跟踪到 `perf_trace.json` |
| `PERF_TRACE=<路径>` | 启动时记录性能跟踪到指定文件 |

---

## 10. 快捷键与鼠标操作

### 10.1 键盘

| 快捷键 | 作用 | 适用范围 |
|--------|------|----------|
| `F11` | 最大化/还原图像窗口 | 查看模式，所有图像窗口 |
| `Ctrl+F` | 最大化/还原图像窗口 | 查看模式，所有图像窗口 |
| `Alt+F4` | 关闭程序窗口 | 由操作系统处理 |

说明：

- 主菜单中显示的 `Ctrl+O`、`Ctrl+S` 是提示文本，当前版本没有绑定对应键盘事件。
- 图像窗口最大化快捷键没有按焦点区分，会同时切换所有已打开图像窗口。
- 批量模式和对比模式没有专用的键盘快捷键，请使用界面按钮。

### 10.2 鼠标

| 操作 | 作用 |
|------|------|
| 滚轮 | 以鼠标位置为中心缩放图像 |
| 左键拖拽 | 平移图像（需启用缩放/平移） |
| `Shift` + 左键按住 | 显示像素坐标和颜色值 |
| 左键点击标签 `+` | 新建对比标签页 |
| 拖动标签 | 调整对比标签页顺序 |

---

## 11. 常见问题与注意事项

### 11.1 打开图像后只看到空白或提示设置

**现象**：窗口打开但没有图像，弹出 `Image settings required`。

**原因**：文件没有可识别的文件头（通常是 YUV/RGB/Bayer 原始数据），程序无法自动探测。

**处理**：在图像窗口菜单栏右侧填写正确的 `width`、`height`，并选择正确的 `format`。
设置有效后会自动加载。若提示文件大小不匹配，请核对宽高和像素格式。

### 11.2 中文显示为方框

**原因**：系统缺少可用的中文字体，或 `i18n_zh_CN.lang` 不在查找路径中。

**处理**：

1. 确认 Windows 字体目录中存在 `msyh.ttc`、`simhei.ttf` 或 `simsun.ttc`。
2. 把 `ImageViewApp/res/i18n_zh_CN.lang` 复制到 `ImageViewApp.exe` 所在目录。
3. 重新启动程序。

### 11.3 最近文件列表为空或项目不可点击

- 最近文件最多保留 10 个。
- 已删除或移动的文件会显示但不可点击。
- `Clear Recent Files` 清空后，退出程序时才会写回 `appConfig.txt`。

### 11.4 批量转换点击开始后没有反应

**原因**：尚未扫描文件，或扫描结果为空。

**处理**：

1. 确认输入目录存在且包含对应扩展名的文件。
2. 点击 `Scan Files`，确认结果表出现待处理文件。
3. 再点击 `Start Convert`。

### 11.5 修改批量设置后结果不对

批量转换在扫描时生成文件列表和目标路径快照。修改输入目录、输入格式、输出目录或输出格式
后，必须重新 `Scan Files`。批量缩放会在输入目录、输出目录、输入格式或原始宽高变化后
强制要求重新扫描。

### 11.6 输出文件被覆盖

批量转换和批量缩放都使用固定命名规则，输出目录中同名文件会被直接覆盖，没有确认提示。
建议为每次任务使用独立输出目录。

### 11.7 批量缩放没有按预期倍数输出

请确认 `Scale Settings` 中选择的倍率：`2x`/`4x` 为放大，`1/2x`/`1/4x` 为缩小。
原始 YUV/RGB 输入会按格式要求对齐宽高，最终尺寸可能略偏离精确倍数。

### 11.8 对比模式 PSNR 显示 N/A

可能原因：

- 两张图尺寸不同；
- 图像无法解码（例如原始 YUV/RGB 未提供尺寸）；
- 像素位深暂不支持计算。

即使 PSNR 不可用，只要文件可读取，十六进制对比仍然可用。

### 11.9 格式转换结果无法直接打开

如果输出目标是 YUV/RGB/Bayer 等原始格式，`Open Result` 会被禁用。请回到查看模式，
手动填写宽高和格式后再打开。

### 11.10 Save / Save As 没有反应

当前版本的 `File > Save` 和 `File > Save As..` 是占位菜单项，尚未实现保存功能。
如需保存处理结果，请使用图像窗口的 `Operation > Format Trans` 或批量转换功能。

### 11.11 达到图像窗口数量上限

最多同时打开 32 个图像窗口。达到上限后请先关闭不需要的窗口，再打开新文件。
当前版本的错误提示文字可能仍显示为 `Maximum image window count (256) reached.`，
但实际上限是 32。

### 11.12 日志文件不存在

- Release 构建没有 `Log to File` 菜单，不会写 `app_debug.log`。
- Debug 构建需要手动勾选 `Debug > Log to File`。
- 日志写入程序当前工作目录，而不是图像所在目录。

### 11.13 超分模式没有走 Anime4K

超分面板在结果里会标注 `Anime4K` 或 `CPU bicubic fallback`：

- 源图宽或高超过 1080p（1920×1080）时，4K 目标小于 2 倍，Anime4K 流水线无法
  处理，会自动改用 CPU 双三次插值适配到 4K，这是预期行为。
- 面板显示 `Anime4K is not available` 时，说明 imagegl 插件、许可证或 GPU 能力
  不可用；此时只有小于 1080p 的源图仍可用双三次回退处理。
- 可通过 `Image Accelerate > Reload image plugin` 或 `Plugin` 菜单确认插件状态与路径。

---

## 附录 A. 菜单结构

```text
File
├── Open
├── Save                  （占位，未实现）
├── Save As..             （占位，未实现）
├── Recent Files
│   ├── 1..10. 文件名
│   └── Clear Recent Files
└── Quit

Settings
├── Background
│   ├── Dark               （暗色，默认）
│   ├── Light              （亮色）
│   └── Classic            （经典）
├── FontSize
│   └── 10 .. 21
└── Language
    ├── English
    └── 中文

View
└── Perf Stats Window

Mode
├── Viewer Mode
└── Compare Mode

Batch
├── Batch Format Trans       （CPU）
├── Batch Scale              （CPU；可选 GPU Anime4K 与插件后处理）
├── Batch Post-process       （需 imagegl 插件）
├── Batch Rename             （CPU，仅改文件名）
└── Batch Watermark          （插件优先，CPU 回退）

Image Accelerate
├── Upscale to 4K            （需插件 IVP_OP_SCALE）
├── Restore                  （需插件 IVP_OP_RESTORE）
├── SDR to HDR               （需插件 IVP_OP_SDR2HDR）
├── HDR to SDR               （需插件 IVP_OP_HDR2SDR）
└── Reload image plugin      （仅插件未就绪时显示）

Plugin
└── <插件名称> (loaded / unavailable)
    ├── 状态、错误原因
    ├── Name / Version / ABI / Sandbox PID
    ├── Capabilities（逐项算子 on/off）
    ├── Paths
    └── Reload

Debug
├── Show FPS
└── Log to File       （仅 Debug 构建）

Help
└── About ImageViewer
```

`View > Perf Stats Window` 打开的窗口内含 `Enable Perf Stats`、`Export to File`、
`Reset` 以及事件列表。

图像窗口菜单：

```text
View
├── CtrlPanel
└── HexPanel

Window
└── MaxView (F11)

Operation
├── Format Trans
├── Denoise
└── Scale

（菜单栏右侧：width / height / format）
```

## 附录 B. 运行时生成的文件

| 文件 | 位置 | 说明 |
|------|------|------|
| `appConfig.txt` | 当前工作目录 | 界面主题（`theme=dark/light/classic`）与最近文件列表（`recent=`），退出时保存；首次启动自动从旧 `recentFiles.txt` 迁移并删除旧文件 |
| `app_debug.log` | 当前工作目录 | 仅 Debug 构建且开启 Log to File 时生成 |
| `perf_trace.json` | 当前工作目录 | 在 Perf Stats 窗口勾选 `Export to File` 后生成 |
| `imgui.ini` | 当前工作目录 | ImGui 窗口布局缓存（由 ImGui 自动维护） |

## 附录 C. 截图清单

本文档仅保留主要功能截图，图片文件位于仓库 `resource/res/` 目录：

| 文件名 | 内容 | 所在章节 |
|--------|------|----------|
| `main-window.JPG` | 主界面与工作区布局 | 3. 界面总览 |
| `image-window.JPG` | 图像窗口与窗口菜单 | 4.3 图像窗口 |
| `image-fmttrans.JPG` | 单张图像格式转换 | 4.6 单张图像格式转换 |
| `image-compare.JPG` | 对比模式与 PSNR/MSE/MD5 结果 | 5.4 十六进制视图与 PSNR/MSE/MD5 |
| `image-batch-fmttrans.JPG` | 批量格式转换面板与结果 | 6. 批量格式转换 |
| `image-batch-scale.JPG` | 批量缩放面板与结果 | 7. 批量缩放 |
| `image-superres.JPG` | 超分面板 | 8. 超分模式 |
