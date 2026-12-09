# ImageViewer 用户手册

> - 适用版本：1.0.0
> - 适用程序：ImageViewApp（图形界面）与 ImageViewUtils（命令行工具）
> - 适用平台：Windows 10/11（64 位）；Linux（x64 / ARM64）
> - 最后更新：2026 年 11 月 13 日

ImageViewer 是一款完全离线运行的图像查看与处理工具。本手册介绍如何启动程序、查看与对比图像、进行单张和批量处理。

---

## 目录

- [1. 快速开始](#1-快速开始)
- [2. 版本与授权](#2-版本与授权)
- [3. 界面与工作模式](#3-界面与工作模式)
- [4. 查看图像](#4-查看图像)
- [5. 对比模式](#5-对比模式)
- [6. 单图处理](#6-单图处理)
- [7. 批量处理](#7-批量处理)
- [8. 图像加速](#8-图像加速)
- [9. 命令行工具](#9-命令行工具)
- [10. 设置、快捷键与本地文件](#10-设置快捷键与本地文件)
- [11. 常见问题](#11-常见问题)
- [附录 A. 菜单结构](#附录-a-菜单结构)
- [附录 B. 输出文件命名](#附录-b-输出文件命名)
- [附录 C. 格式支持](#附录-c-格式支持)
- [附录 D. 相关文档](#附录-d-相关文档)

---

## 1. 快速开始

### 1.1 安装与启动

ImageViewer 是绿色软件，无需安装：

1. 将发行包解压到任意目录（路径中建议不要包含特殊字符）。
2. 双击 `ImageViewApp.exe` 启动程序；Linux 下运行同目录中的 `ImageViewApp`。
3. 程序默认以 1280 × 800 窗口启动。首次打开时工作区为空。
4. 界面语言会根据系统语言自动选择中文或英文，可在 `Settings > Language` 中切换。

发行包中通常包含：

| 文件 | 用途 |
|------|------|
| `ImageViewApp`（Windows 下为 `.exe`） | 图形界面主程序 |
| `formattrans`、`scale`、`rotate`、`imgproc` | 命令行工具，见第 9 节 |
| `i18n_zh_CN.lang` | 中文界面语言文件 |

程序不会修改系统设置，也不会在系统中留下安装信息。卸载时直接删除整个程序目录即可。

需要批量或脚本处理时，可以使用图形界面的批量功能，或第 9 节的命令行工具。

### 1.2 打开图像

支持以下方式：

- 菜单 `File > Open`，在文件对话框中一次选择多个文件。
- 把文件或目录直接拖入主窗口。
- 菜单 `File > Recent Files` 打开最近文件；最多保留 10 个，文件不存在时该项不可点击。
- `File > Recent Files > Clear Recent Files` 清空最近文件列表。

拖入目录时，程序只扫描该目录第一层的图像文件，不会递归扫描子目录。

普通图片（PNG、JPEG、BMP、TIFF 等；WebP 是否可用取决于发行版本）会自动识别格式。原始像素文件（YUV、RGB、GRAY、BAYER 等）没有文件头，打开时会提示 “Image settings required”，需要在图像窗口顶部手动填写宽、高和格式，填写正确后会自动加载。

### 1.3 基本查看

在图像窗口内：

- 滚轮：以鼠标位置为中心缩放。
- 按住鼠标左键拖动：平移图像。
- 双击鼠标左键：恢复 100% 缩放并回到左上角。
- `Shift` + 鼠标左键点击：打开像素检查器，查看该像素的坐标和通道值。
- `F11` 或 `Ctrl+F`：最大化/还原图像窗口。

> `F11` 和 `Ctrl+F` 是全局快捷键，会同时切换所有已打开图像窗口的最大化状态，而不只是当前窗口。

### 1.4 处理一张图

在图像窗口菜单栏选择 `Operation`：

- `Format Trans`：转换格式。
- `Denoise`：CPU 去噪。
- `Deblur...`：用 Anime4K 去模糊（需 imagegl 插件）。
- `Scale`：按 2×、4×、1/2×、1/4× 缩放。
- `Split Frames...`：把一个多帧原始像素文件按帧拆成多个文件。

这些操作都只处理当前图像，默认输出到源文件所在目录；去噪、去模糊和缩放会自动添加固定后缀，格式转换则默认保留原文件名（可手动修改）。详细说明见第 6 节。

### 1.5 批量处理与图像加速

`Batch` 菜单提供批量格式转换、批量缩放、批量后处理、批量重命名和批量水印（Pro）；`Image Accelerate` 菜单提供 Upscale to 4K、Restore、SDR to HDR、HDR to SDR。

批量格式转换、批量缩放、批量重命名是 CPU 实现；批量后处理、批量水印和图像加速依赖 imagegl 插件。**绿色包不包含插件**，未安装时这些菜单项会置灰并显示查找路径与原因，安装后可用 `Image Accelerate > Reload image plugin` 立即重新探测。

- 批量：`Batch > Batch Format Trans` / `Batch Scale` / `Batch Post-process` / `Batch Rename` / `Batch Watermark (Pro)`
- 图像加速：`Image Accelerate > Upscale to 4K` / `Restore` / `SDR to HDR` / `HDR to SDR`

---

## 2. 版本与授权

ImageViewer 的 GUI 与命令行工具免费使用，不需要激活码或联网授权。绿色包内的 CPU 功能均可直接使用。

GPU 功能（图像加速、批量后处理、批量水印、HDR 转换）由独立的 imagegl 插件提供，插件及其许可证需要单独获取，不随绿色包分发；插件缺失时相关菜单项不可用。

---

## 3. 界面与工作模式

### 3.1 主界面组成

1. **主菜单栏**：File、Settings、View、Mode、Batch、Image Accelerate、Plugin、Debug、Help。
2. **工作区**：查看模式下显示多个图像窗口；对比、批量、图像加速模式下显示对应的全区域面板。
3. **通知提示**：加载失败、转换完成等信息以浮层提示显示。
4. **状态信息**：开启 `Debug > Show FPS` 后，菜单栏右侧显示 FPS 和帧耗时。

### 3.2 工作模式

| 模式 | 入口 | 用途 |
|------|------|------|
| 查看模式（Viewer Mode） | `Mode > Viewer Mode` | 打开并查看一张或多张图像 |
| 对比模式（Compare Mode） | `Mode > Compare Mode` | 并排比较两个文件的字节内容和 PSNR |
| 批量格式转换（Batch Format Trans） | `Batch > Batch Format Trans` | 转换目录中的图像格式 |
| 批量缩放（Batch Scale） | `Batch > Batch Scale` | 按倍率批量缩放目录中的图像 |
| 批量后处理（Batch Post-process） | `Batch > Batch Post-process` | 批量去噪 + 锐化（imagegl 插件） |
| 批量重命名（Batch Rename） | `Batch > Batch Rename` | 按模板批量重命名图像 |
| 批量水印（Batch Watermark） | `Batch > Batch Watermark (Pro)` | 批量叠加文字水印（imagegl 插件） |
| Upscale to 4K | `Image Accelerate > Upscale to 4K` | 将单张图像放大到 4K 范围 |
| Restore | `Image Accelerate > Restore` | 同尺寸增强单张图像 |
| SDR to HDR | `Image Accelerate > SDR to HDR` | 将 SDR 图像转换为 HDR10 AVIF |
| HDR to SDR | `Image Accelerate > HDR to SDR` | 将 HDR 源图转换为 8-bit SDR 图片 |

模式切换的行为：

- 查看模式下打开的图像窗口不会被关闭；切到其他模式时只是隐藏，切回查看模式后仍在。
- 对比、批量、图像加速面板会占用主菜单栏以下的整个工作区，主菜单栏始终可用。
- 各个批量/加速面板没有关闭按钮，需要切换到 `Mode > Viewer Mode` 或 `Mode > Compare Mode` 离开。
- 对比模式窗口右上角的关闭按钮等同于退出对比模式并返回查看模式。

### 3.3 图像窗口管理

- 同时最多打开 32 个图像窗口。
- 每个图像窗口的标题栏显示 `Image ID n : 文件路径`。
- 图像加载中时，标题会显示 `[Loading...]`。
- 关闭图像窗口会释放对应的窗口位置，之后可以继续打开新图像。
- 达到窗口上限时程序会给出提示，关闭不需要的窗口后即可继续打开。

---

## 4. 查看图像

### 4.1 图像窗口菜单

每个图像窗口都有自己的菜单栏：

| 菜单 | 菜单项 | 说明 |
|------|--------|------|
| View | CtrlPanel | 显示/隐藏控制面板（缩放比例、显示尺寸、鼠标像素坐标、平移偏移） |
| View | HexPanel | 显示/隐藏十六进制查看器 |
| View | InfoPanel | 显示/隐藏文件、像素与 EXIF 信息面板 |
| Window | MaxView（F11） | 最大化/还原当前窗口 |
| Operation | Format Trans | 打开单图格式转换窗口 |
| Operation | Denoise | 打开单图去噪窗口（CPU） |
| Operation | Deblur... | 打开单图去模糊窗口（imagegl 插件） |
| Operation | Scale | 打开单图缩放窗口 |
| Operation | Split Frames... | 打开帧拆分窗口（原生多帧原始像素） |

图像窗口顶部右侧还有宽、高、格式三个控件，用于原始像素文件的手动设置或重新加载。

### 4.2 缩放与平移

- 滚轮缩放范围取决于图像尺寸：最小可缩放到整张图适配窗口，最大可放大到 1 个图像像素对应约 1 个屏幕像素。
- 缩放以鼠标位置为锚点，不会跳到图像中心。
- 按住鼠标左键拖动平移；平移范围限制在图像边界内。
- 双击图像恢复 100% 缩放和初始位置。
- 在 CtrlPanel 中可以：
  - 勾选/取消 `Enable Zoom/Pan` 临时禁用缩放和平移。
  - 勾选/取消 `Maintain Aspect Ratio`。
  - 点击 `Reset Zoom/Pan` 恢复缩放和位置。
  - 查看 `Texture Size`、`Display Size`、`Zoom Level`、`Pan Offset`、`Mouse Pos`。
- CtrlPanel 是独立窗口，点击标题栏关闭按钮会隐藏；`View > CtrlPanel` 的勾选状态会同步取消，再次勾选即可重新显示。

### 4.3 十六进制查看

`View > HexPanel` 打开内存编辑器，显示当前图像**解码后的像素缓冲区**，不是原始压缩文件字节；只有在图像成功解码后才会显示内容。十六进制视图与缩放/平移互不影响，可用于检查像素排列、通道顺序和原始数值。点击标题栏关闭按钮会隐藏窗口，`View > HexPanel` 的勾选状态同步取消。

### 4.4 原始像素文件

打开无法自动识别格式的文件时，会提示 “Image settings required”：

1. 点击 `OK` 关闭提示。
2. 在图像窗口顶部填写 `width`、`height`。
3. 在 `format` 下拉框选择正确的原始格式。
4. 设置有效后图像自动重新加载。

如果宽高与文件大小不匹配，图像可能无法加载或显示异常。请确认文件确实是未压缩的原始像素缓冲区，而不是带文件头的普通图片。

### 4.5 多窗口操作

- `File > Open` 一次选择多个文件时，会依次打开为多个图像窗口。
- 拖入多个文件时，每个文件打开一个窗口。
- 拖入一个目录时，目录第一层的所有可识别图像会批量打开。
- 窗口会按级联方式错开排列，避免完全重叠。
- `F11` / `Ctrl+F` 会影响所有图像窗口，而不是只影响当前窗口。

### 4.6 信息面板（InfoPanel）

`View > InfoPanel` 打开信息面板，分为三块：

- **File**：完整路径、文件名、文件大小、修改时间、格式与扩展名；
- **Image**：宽、高、通道数、位深、步长、色彩空间以及是否为原生像素格式；
- **EXIF**：相机厂商与型号、镜头、曝光时间、光圈、ISO、焦距、拍摄时间、方向、色彩空间与 GPS。

普通图片（JPEG/TIFF/PNG/WebP/HEIF 等）会尽量读取 EXIF；原始像素文件与不含 EXIF 的图片只显示文件与像素信息，面板提示 `No EXIF data`。

---

## 5. 对比模式

### 5.1 用途

对比模式不是图像预览，而是把两个文件的字节内容并排显示为十六进制视图，并计算 PSNR/MSE。它适合：

- 检查两次编码/转换后的文件是否完全一致。
- 比较压缩前后的质量差异。
- 排查文件头、对齐、像素数据差异。

### 5.2 基本操作

1. 打开 `Mode > Compare Mode`。
2. 点击 `Open A...` 选择左侧文件，点击 `Open B...` 选择右侧文件。
3. 两个文件都加载后，底部显示 PSNR、MSE 以及两个文件的 MD5。
4. 点击 `Recompute` 重新计算。
5. 勾选 `Sync scroll` 后，两侧十六进制视图会同步滚动。
6. 点击标签栏右侧的 `+` 新建一个对比标签页；点击标签上的关闭按钮关闭该标签页。
7. 关闭对比窗口或选择其他模式即可离开。

也可以直接拖入文件：

- 拖入两个或更多文件：前两个分别填入 A、B。
- 拖入一个文件：放到鼠标所在的左侧或右侧面板。

### 5.3 PSNR 显示规则

- 两侧文件都能解码且尺寸一致时，显示 `PSNR: xx.xx dB (MSE ...)`。
- 尺寸不一致时显示 `PSNR: N/A (dimensions differ: ...)`。
- 无法解码时显示 `PSNR: N/A (image could not be decoded; hex comparison is still available)`。
- 像素位深不受支持时显示 `PSNR: N/A (unsupported pixel depth)`。
- 计算过程中显示 `PSNR: computing...`。

### 5.4 MD5 显示规则

- PSNR 信息与 `MD5 A: <32位十六进制>`、`MD5 B: <32位十六进制>` 全部显示在同一行。
- MD5 基于磁盘上的原始文件字节，与十六进制视图一致。
- 文件读取失败时对应位置显示 `MD5: N/A`。
- MD5 不依赖图像解码，因此即使 PSNR 不可用，MD5 仍会显示。

即使 PSNR 不可用，十六进制对比仍然可用。

---

## 6. 单图处理

单图处理在查看模式下进行。打开图像后，在图像窗口选择 `Operation > Format Trans`、`Denoise`、`Deblur...`、`Scale` 或 `Split Frames...`。

### 6.1 共同规则

- 输出目录留空或保持默认时，输出到源文件所在目录。
- 输出格式下拉框只列出当前版本支持的写入格式。格式名称后的标记含义：
  - `(RW)`：可读取，也可写入。
  - `(W)`：只能写入。
  - `(R)`：只能读取（不会出现在输出格式列表中）。
- 大多数处理都提供 `Same as source`（与源格式相同）选项；选择后输出扩展名跟随源文件。
- 去噪和缩放会使用“源文件名 + 固定后缀”；格式转换默认保留原文件名，可在 `File name` 中修改。固定后缀见附录 B。
- 处理完成后通常会显示结果信息，并提供 `Copy Path`、`Open Result`、`Open Folder`：
  - `Copy Path`：复制输出文件路径。
  - `Open Result`：在查看器中打开结果（仅普通格式且文件存在时可用）。
  - `Open Folder`：在系统文件管理器中定位输出文件。
- 同一个输出目录中重复处理同名文件会覆盖已有文件。建议为不同处理设置不同输出目录，或先确认文件名。

### 6.2 单图格式转换（Format Trans）

入口：图像窗口 `Operation > Format Trans`。

界面字段：

| 字段 | 说明 |
|------|------|
| Format | 目标格式，列出所有可写格式 |
| Directory | 输出目录，默认源文件目录 |
| File name | 输出文件名，默认源文件名；切换格式时会自动改成对应扩展名 |
| Final path | 最终完整路径预览 |

操作步骤：

1. 选择目标 `Format`。
2. 确认 `Directory` 和 `File name`。
3. 点击 `Image Trans`。
4. 转换过程中显示进度和 `Converting...`，可点击 `Cancel` 取消。
5. 完成后可打开结果或复制路径。

默认行为：

- 首次打开时，如果源格式本身可写，默认目标格式为源格式；否则回退到 PNG。
- 原始像素格式不会被自动选为目标格式，避免生成无法直接重新打开的文件。
- 如果修改了设置但没有重新转换，界面会提示 `Settings changed since last conversion`，这不是错误，只是提醒当前结果对应旧设置。

常见错误：

- `Output directory does not exist`：输出目录不存在，请重新选择。
- `Output path matches the source image`：输出路径和源文件相同，会覆盖源文件，请改名或换目录。
- `File name is empty`：文件名为空。
- `Source image is not available`：图像尚未加载完成或数据不可用。

### 6.3 单图去噪（Denoise）

入口：图像窗口 `Operation > Denoise`。

界面字段：

| 字段 | 说明 |
|------|------|
| Algorithm | 去噪算法：`Average`、`Median`、`Gaussian`，默认 `Average` |
| Output Format | 输出格式，默认 `Same as source` |
| Directory | 输出目录，默认源文件目录 |
| Output | 最终输出路径预览 |

操作步骤：

1. 选择 `Algorithm`。
2. 选择 `Output Format`（通常保持 `Same as source`）。
3. 确认 `Directory`。
4. 点击 `Start Denoise`。
5. 运行中可点击 `Cancel`；完成后可复制路径、打开结果或打开所在目录。

说明：

- 去噪没有强度参数，只能选择算法。
- 输出文件名后缀为 `_denoise`，例如 `photo.png` → `photo_denoise.png`。
- 去噪始终使用 CPU 滤波器，`Average`/`Median`/`Gaussian` 均不受版本或图像尺寸影响。

### 6.4 单图去模糊（Deblur）

入口：图像窗口 `Operation > Deblur...`。

界面字段：

| 字段 | 说明 |
|------|------|
| Mode | `Original`（Sobel 梯度 + 多项式细化，默认）或 `DoG`（高斯差分） |
| Output Format | 输出格式，默认 `Same as source` |
| Directory | 输出目录，默认源文件目录 |
| Output | 最终输出路径预览 |

说明：

- 去模糊由 imagegl 插件执行，没有 CPU 回退；插件或 Deblur 算子不可用时，窗口显示 `Deblur is not available` 与具体原因，`Start` 保持禁用。
- 输出尺寸与源图相同，文件名后缀为 `_deblur`。
- 处理完成后可以复制路径、打开结果或打开所在目录。

### 6.5 单图缩放（Scale）

入口：图像窗口 `Operation > Scale`。

界面字段：

| 字段 | 说明 |
|------|------|
| Factor | `2x`、`4x`、`1/2x`、`1/4x`，默认 `2x` |
| Target Size | 按当前倍率计算出的目标尺寸 |
| Output Format | 输出格式，默认 `Same as source` |
| Directory | 输出目录，默认源文件目录 |
| Output | 最终输出路径预览 |

操作步骤：

1. 选择 `Factor`。
2. 确认 `Target Size` 没有显示 `Output size exceeds the limit`。
3. 选择 `Output Format` 和 `Directory`。
4. 点击 `Start Scale`。
5. 运行中可点击 `Cancel`；完成后可打开结果。

说明：

- 输出后缀随倍率变化：`_x2`、`_x4`、`_half`、`_quarter`。例如 `photo.png` 选择 2x 后输出 `photo_x2.png`，选择 1/2x 后输出 `photo_half.png`。
- 单边输出尺寸上限为 16384 像素；超过时无法开始缩放。
- 单图缩放不提供插值算法选择；批量缩放才提供 `Nearest`、`Bilinear`、`Bicubic`。
- 单图缩放始终使用 CPU 双三次插值。

### 6.6 帧拆分（Split Frames）

入口：图像窗口 `Operation > Split Frames...`。用于把连续存放多帧的原始像素文件（例如批量 dump 的 YUV 帧）拆成单帧文件。

前提条件：

- 当前图像必须是原生像素格式；普通图片（带文件头）不会启用拆分。
- 图像窗口顶部的 `width`、`height`、`format` 必须正确，程序据此计算单帧字节数。
- 源文件大小必须是单帧字节数的整数倍，否则提示 `File size is not a multiple of one frame`。

界面字段：

| 字段 | 说明 |
|------|------|
| Frame Count | 计算出的帧数（只读） |
| File Name | 命名模板，支持 `{name}` 与 `{index}`，默认 `{name}_{index}` |
| Start Index | 起始序号，默认 1 |
| Index Width | 序号位宽，默认 4（生成 `0001` 这样的编号） |
| Skip existing files | 勾选后已存在的输出文件跳过，不覆盖 |
| Directory | 输出目录，默认源文件目录 |

操作步骤：

1. 确认 `Frame Count` 与预期一致。
2. 设置命名模板、起始序号和位宽。
3. 选择输出目录。
4. 点击 `Start Split`。
5. 结果表逐帧显示 `Frame`、`Output File`、`Result`；可随时 `Cancel`。

### 6.7 单图处理注意事项

- 单图格式转换、去噪、去模糊、缩放、帧拆分都作用于当前图像窗口，不处理目录中的其他文件。
- 如果图像仍在加载（标题显示 `[Loading...]`），操作按钮会禁用，等待加载完成即可。
- 原始像素输入可以转换为普通图片格式，便于后续直接重新打开；反向转换为原始格式时，需要记录宽高和格式。
- 如果输出格式下拉框中没有某个格式，说明当前版本未包含该格式支持。
- 关闭图像窗口不会中断已经开始的后台任务（去噪、去模糊、缩放、帧拆分）；任务完成时仍会显示结果通知。

---

## 7. 批量处理

批量格式转换、批量缩放和批量重命名在本地 CPU 上完成；批量后处理与批量水印由 imagegl 插件执行。所有批量模式都只扫描输入目录第一层。

### 7.1 批量格式转换（Batch Format Trans）

入口：`Batch > Batch Format Trans`。

界面分区：

1. **Src Settings**：选择输入格式标签页。
   - `JPEG`、`PNG`、`TIFF`、`WebP`：只扫描对应扩展名的文件。
   - `YUV/RGB`：扫描原始像素格式，需要填写 `width`、`height` 并选择 `format`。
2. **Dst Settings**：设置 `Output Directory` 和 `Output Format`。
3. **Dir Operation**：`Scan Files`、`Start Convert`、`Cancel`。
4. **Transfer Result**：结果表，列为 `Src`、`Dst`、`Result`。

操作步骤：

1. 在 `Src Settings` 选择正确的输入格式标签页。
2. 填写或选择 `Input Directory`。
3. 设置 `Output Directory` 和 `Output Format`。
4. 点击 `Scan Files`，结果表会列出扫描到的文件。
5. 点击 `Start Convert`。
6. 运行中可点击 `Cancel`；结果表中的状态会从 `Pending` 变为 `Success` 或 `Failed`。

重要规则：

- 输入目录只扫描第一层，不递归子目录。
- 扫描会按当前输入格式的扩展名过滤文件。
- 如果在 `Scan Files` 之后修改了输入格式、输入目录、输出目录或输出格式，请再次点击 `Scan Files`，否则结果表可能仍是旧列表，输出路径或扩展名也可能与当前设置不一致。
- 输出文件名保持源文件主名，扩展名改为目标格式；不添加额外后缀。
- 如果输出目录等于输入目录且目标格式与源格式相同，输出会覆盖源文件。建议使用独立输出目录。
- 如果输出格式列表包含原始像素格式，生成的文件没有文件头，需要记录宽高和格式才能重新打开。

### 7.2 批量缩放（Batch Scale）

入口：`Batch > Batch Scale`。

界面分区：

1. **Src Settings**：`JPEG`、`PNG`、`TIFF`、`WebP`、`YUV/RGB` 标签页。
2. **Scale Settings**：
   - `Factor`：`2x`、`4x`、`1/2x`、`1/4x`。
   - `Interpolation`：`Nearest`、`Bilinear`、`Bicubic`。
   - `Use GPU (Anime4K)`：勾选后由 imagegl 插件做 GPU 缩放；插件缺失时显示 `Anime4K is not available`。
   - `Post-process > After scaling`：勾选后可在缩放后追加一次去噪（`Off` / `Bilateral - Mean` / `Median` / `Mode`）和锐化（`Off` / `Deblur - Original` / `Deblur - DoG`）；该步骤同样需要插件。
3. **Dst Settings**：`Output Directory`，界面会显示命名规则 `Naming: <name>_scaled.<original extension>`。
4. **Dir Operation**：`Scan Files`、`Start Scale`、`Cancel`。
5. **Scale Result**：结果表，列为 `Src`、`Dst`、`Result`、`Message`，并显示进度和成功/失败计数。

操作步骤：

1. 选择输入格式标签页并填写 `Input Directory`。
2. 选择 `Factor` 和 `Interpolation`，按需勾选 GPU 与后处理。
3. 设置 `Output Directory`。
4. 点击 `Scan Files`。
5. 点击 `Start Scale`。
6. 运行中可点击 `Cancel`；完成后查看结果表和失败原因。

重要规则：

- 批量缩放会保留源文件扩展名，只添加 `_scaled` 后缀。例如 `photo.jpg` → `photo_scaled.jpg`。
- 批量缩放会校验扫描参数：如果扫描后修改了输入目录、输入格式、输出目录，或原始格式的宽高，界面会提示 `Settings changed. Scan Files again before starting.`，此时 `Start Scale` 不可用，必须重新扫描。只修改倍率、插值或后处理选项不需要重新扫描，下一次开始时会使用新值。
- 未扫描时会提示 `Scan Files first.`。
- 输入目录或输出目录不存在时，扫描会显示对应错误。
- 单边输出尺寸上限同样为 16384 像素。

### 7.3 批量后处理（Batch Post-process）

入口：`Batch > Batch Post-process`。一次插件调用内完成“去噪 → 锐化”，不改变图像尺寸。

界面分区：

1. **Src Settings**：`JPEG`、`PNG`、`TIFF`、`WebP`、`YUV/RGB` 标签页；原始格式需要 `Width`、`Height` 和 `Format`。
2. **Post Settings**：
   - `Denoise`：`Off`、`Bilateral - Mean`、`Bilateral - Median`、`Bilateral - Mode`；
   - `Sharpen`：`Off`、`Deblur - Original`、`Deblur - DoG`；
   - 两级都选 `Off` 时提示 `Select at least one stage (denoise or sharpen).`。
3. **Dst Settings**：`Output Directory`，命名规则 `<name>_post.<original extension>`。
4. **Dir Operation**：`Scan Files`、`Start Post-process`、`Cancel`。
5. **Post-process Result**：`Src`、`Dst`、`Result`、`Message` 与成功/失败计数。

说明：

- 后处理完全由 imagegl 插件执行，没有 CPU 回退；插件缺失时显示 `Post-process requires the imagegl plugin`，`Start Post-process` 保持禁用。
- 与批量缩放一样，扫描后修改输入/输出目录或原始格式宽高需要重新 `Scan Files`。

### 7.4 批量重命名（Batch Rename）

入口：`Batch > Batch Rename`。只改文件名，不移动目录、不修改文件内容。

界面分区：

1. **Src Settings**：`Input Directory` 与 `File Filter`（`Images` 只扫描支持的图片，`All Files` 扫描全部文件，界面会提示 `All Files includes non-image files.`）。
2. **Rename Settings**：
   - `Name Template`：支持 `{name}` 与 `{index}`，默认 `{name}_{index}`；
   - `Start Index`：起始序号，默认 1；
   - `Number Width`：`{index}` 的补零位宽，4 会把 1 变成 `0001`；
   - `Conflict Policy`：`Skip Conflicts`（跳过冲突）或 `Auto Number`（自动追加编号）；
   - `Example`：按当前设置实时展示改名前后示例。
3. **Dir Operation**：`Scan Files`、`Confirm Rename` → `Start Rename`、`Cancel`。
4. **Rename Result**：`New Name`、`Result`、`Message`，并显示成功/失败/跳过计数。

说明：

- 扫描后结果表的 `Result` 会预览为 `Ready`、`Unchanged`、`Conflict`、`Invalid`；存在 `Invalid` 时必须先修正模板或文件名。
- 点击 `Confirm Rename` 后进入确认页，列出可改名文件数、将跳过的冲突与未变化文件，并提示 **This operation cannot be undone.**
- 执行中显示 `Renaming files...`，结束后 `Finalizing...` 直到全部完成；中途取消时状态标记为 `Cancelled`。

### 7.5 批量水印（Batch Watermark，Pro）

入口：`Batch > Batch Watermark (Pro)`。在目录内每张图片上叠加同一段 ASCII 文字水印。

界面分区：

1. **Src Settings**：`Input Directory`，扫描该目录下所有受支持的图片。
2. **Watermark Settings**：
   - `Watermark Text`：仅支持可打印 ASCII，小写按大写渲染；
   - `Font Pixel Height`、`Color`、`Opacity`；
   - `Height Ratio`、`Center X`、`Center Y`、`Rotation`；
   - `Tile` 与 `Tile Spacing`：平铺水印及间距。
3. **Dst Settings**：`Output Directory` 与 `Output Format`（`Same as source` 或指定格式），命名规则 `<name>_watermarked.<extension>`。
4. **Dir Operation**：`Scan Files`、`Start Watermark`、`Cancel`。
5. **Watermark Result**：`Src`、`Dst`、`Result`、`Message` 与成功/失败计数。

说明：

- 水印由 imagegl 插件执行；插件缺失时显示 `Watermark is not available` 与具体原因，按钮禁用。
- 输出图片尺寸不变，水印按 `Height Ratio`、中心位置与旋转参数叠加。

### 7.6 批量处理注意事项

- 批量面板没有关闭按钮；离开时使用 `Mode > Viewer Mode` 或 `Mode > Compare Mode`。
- 批量任务运行期间可以取消，但已经写出的文件不会自动删除。
- 批量缩放/后处理/水印的结果表会在 `Message` 列显示失败原因；批量格式转换只显示 `Failed`，可检查输入/输出目录是否正确、文件是否被其他程序占用。
- 各模式的开始按钮不同：`Start Convert`、`Start Scale`、`Start Post-process`、`Start Rename`、`Start Watermark`。

---

## 8. 图像加速

图像加速处理单张图像，入口在 `Image Accelerate` 菜单，由 imagegl 插件执行。

**绿色包不包含插件**。把 `imagegl_plugin.dll` 与 `imagegl_plugin.lic` 放到 `<程序目录>/plugins/imagegl/`（程序也会查找 `<程序目录>/plugins/` 和 `<程序目录>/`），然后执行 `Image Accelerate > Reload image plugin`，菜单项就会从置灰变为可用。菜单会显示插件查找路径与失败原因（如 `Plugin not found`、`License invalid`、`OpenGL 3.3 unavailable`），便于排查。

四个功能都处理**带文件头的图片**。Upscale to 4K、Restore 和 SDR to HDR 支持常规图片格式（如 PNG、JPEG、BMP、TIFF，以及当前版本支持的 WebP、HEIF、AVIF）；HDR to SDR 只接受 Radiance `.hdr`，以及 10/12-bit PQ/HLG 的 HEIF/HEIC/AVIF。原始像素格式（YUV、RGB、GRAY、BAYER）没有文件头，无法自动探测宽高，不能作为图像加速的输入。

### 8.1 Upscale to 4K

入口：`Image Accelerate > Upscale to 4K`。

用途：把单张图像等比放大，使其不超过 3840 × 2160（4K）范围。例如 16:9 图像会放大到 3840 × 2160，4:3 图像会放大到 2880 × 2160。

界面字段：

| 字段 | 说明 |
|------|------|
| Input Image | 输入图像路径，可点击 `Browse` 选择 |
| Source | 显示源尺寸、格式和目标尺寸 |
| Preset | `hq-a`、`hq-b`、`hq-c`、`hq-d`、`fast-a`、`fast-b`、`fast-c`、`fast-d`，默认 `hq-a` |
| Output Directory | 输出目录，留空则写到源文件所在目录 |
| 输出目录右侧整数框 | GPU 纹理预算（MB），0 表示不限制 |
| Output Format | `Same as source` 或可写格式 |
| Output | 输出路径预览 |

操作步骤：

1. 选择输入图像。
2. 选择 `Preset`。`hq-*` 和 `fast-*` 各四档，默认 `hq-a`；不同档位在速度与效果上不同，建议先用小图试跑。`hq-c` / `fast-c` 与 `hq-d` / `fast-d` 的首级使用放大加降噪模型，其中 `hq-d` / `fast-d` 更偏向“放大 + 降噪”。
3. 设置 `Output Directory` 和 `Output Format`。
4. 点击 `Start Upscale`。
5. 运行中可点击 `Cancel`；完成后结果显示 `Scaled: 宽 x 高 (Anime4K)` 或 `Scaled: 宽 x 高 (CPU bicubic fallback)`。

说明：

- 输出后缀为 `_4k`，例如 `photo.png` → `photo_4k.png`。
- 输出格式默认跟随源格式；也可以选择其他可写格式。
- 小图会使用 Anime4K 放大。如果源图宽度超过 1920 或高度超过 1080，就无法在 4K 范围内再放大 2 倍，程序会自动改用 CPU 双三次插值，结果会明确标注 `CPU bicubic fallback`。
- 需要 Anime4K 放大的源图依赖 imagegl 插件与可用的 GPU；插件缺失或 GPU 不可用时无法开始，可先检查 `Image Accelerate` 菜单显示的插件状态与显卡驱动。
- 纹理预算用于限制 GPU 中间纹理占用；不确定时保持默认 0。

### 8.2 Restore

入口：`Image Accelerate > Restore`。

用途：使用 Anime4K Restore 对图像做同尺寸增强，输出尺寸与源图相同，不做放大。

界面字段：

| 字段 | 说明 |
|------|------|
| Input Image | 输入图像路径 |
| Source | 显示源尺寸、格式和输出尺寸（与源相同） |
| Preset | 恢复预设 |
| Texture Budget (MB) | GPU 纹理预算，0 表示不限制 |
| Output Directory | 输出目录，留空则写到源文件所在目录 |
| Output Format | `Same as source` 或可写格式 |
| Output | 输出路径预览 |

可选的 `Preset`：

- `Restore CNN VL (quality)`（默认）
- `Restore CNN L`
- `Restore CNN M (fast)`
- `Restore CNN Soft VL`
- `Restore CNN Soft M`
- `Restore GAN UL`

操作步骤：

1. 选择输入图像。
2. 选择 `Preset`。
3. 设置输出目录和输出格式。
4. 点击 `Start Restore`。
5. 运行中可点击 `Cancel`；完成后结果显示 `Restored: 宽 x 高`。

说明：

- 输出后缀为 `_restore`，例如 `photo.png` → `photo_restore.png`。
- Restore 只支持 GPU 路径，没有 CPU 回退。插件或算子不可用时界面提示 `Anime4K is not available` 与具体原因，`Start Restore` 保持禁用。
- 输出尺寸与源图一致，不要把它当作放大工具；需要放大请使用 Upscale to 4K。

### 8.3 SDR to HDR

入口：`Image Accelerate > SDR to HDR`。

用途：把普通 SDR 图像转换为 HDR10（PQ10）AVIF 文件，输出尺寸与源图相同。

界面字段：

| 字段 | 说明 | 默认值 |
|------|------|--------|
| Input Image | 输入图像路径 | - |
| Source | 源尺寸、格式和输出尺寸 | - |
| SDR White (nits) | SDR 白电平亮度 | 100 |
| Diffuse White (nits) | 漫反射白目标亮度 | 203 |
| Peak Brightness (nits) | HDR 峰值亮度，范围 1–10000 | 1000 |
| Highlight Knee | 高光压缩起点，范围 0–1 | 0.90 |
| Highlight Gamma | 高光滚降曲线，范围 0.1–10 | 2.00 |
| Quality | 编码质量，范围 0–100 | 90 |
| Encoder Speed | 编码速度，范围 0–9 | 6 |
| Output Directory | 输出目录，留空则写到源文件所在目录 | - |
| Output Format | 固定为 `AVIF (HDR10)` | - |
| Output | 输出路径预览 | - |

操作步骤：

1. 选择输入图像。
2. 按需要调整亮度、高光和编码参数。大多数情况下保持默认即可。
3. 设置 `Output Directory`。
4. 点击 `Start SDR to HDR`。
5. 运行中可点击 `Cancel`；完成后显示 `Success`、输出尺寸、峰值亮度和输出路径。

说明：

- 输出后缀为 `_hdr`，扩展名固定为 `.avif`，例如 `photo.png` → `photo_hdr.avif`。
- 输出为 10-bit HDR10（PQ10）AVIF，包含 BT.2020 色域、PQ 亮度曲线和母版显示信息。
- 需要播放器或查看器支持 HDR AVIF 才能正确显示亮度效果。
- 由 imagegl 插件执行。如果界面提示 `HDR conversion is not available` 或 `HDR AVIF output is not available`，说明插件、算子或 AVIF 编码器不可用，`Start SDR to HDR` 会保持禁用。
- SDR White、Diffuse White、Peak Brightness 的单位都是 nits（cd/m²）。不确定时不要随意把 Peak Brightness 调得很高，否则高光可能过曝或与目标显示器不匹配。
- Highlight Knee 越小，高光压缩开始得越早；Highlight Gamma 控制滚降曲线形状。
- 输出尺寸不变，不会放大图像。

### 8.4 HDR to SDR

入口：`Image Accelerate > HDR to SDR`。

用途：把 HDR 源图通过 GPU 色调映射转换为普通 8-bit SDR 图片，输出尺寸与源图相同。

支持的输入：

- Radiance `.hdr`（线性浮点）。
- 10/12-bit PQ 或 HLG 的 HEIF/HEIC/AVIF。

普通 8-bit HEIF/AVIF 或 SDR 图像不能作为输入，程序会提示 `HDR source is not PQ or HLG`。

界面字段：

| 字段 | 说明 | 默认值 |
|------|------|--------|
| Input Image | 输入图像路径，可点击 `Browse` 选择 | - |
| Source | 源尺寸、格式和输出尺寸 | - |
| Tone Mapping Operator | `BT.2390`、`Reinhard`、`None` | `BT.2390` |
| Target Nits | SDR 目标亮度，范围 1–10000 | 100 |
| Source Peak (0 = auto) | 源峰值亮度；0 表示自动读取元数据或测量内容峰值 | 0 |
| Exposure (EV) | 曝光补偿，范围 -5–5 stops | 0 |
| Output Directory | 输出目录，留空则写到源文件所在目录 | - |
| Output Format | 默认为 `PNG`，也可选择其他可写常规格式 | `PNG` |
| Output | 输出路径预览 | - |

操作步骤：

1. 选择输入图像。
2. 按需要调整色调映射、目标亮度和曝光。大多数情况下保持默认即可。
3. 设置 `Output Directory` 和 `Output Format`。
4. 点击 `Start HDR to SDR`。
5. 运行中可点击 `Cancel`；完成后显示 `Success`、输出尺寸、源峰值和输出路径。

说明：

- 输出后缀为 `_sdr`，默认输出 PNG，例如 `photo.hdr` → `photo_sdr.png`。
- 输出为 8-bit RGBA SDR 图片；Radiance `.hdr` 的 1.0 按漫反射白（100 nits）处理，HEIF/AVIF 按 PQ/HLG 传递函数处理。
- 由 imagegl 插件做 GPU 色调映射。如果界面提示 `HDR to SDR conversion is not available`，说明插件或该算子不可用，`Start HDR to SDR` 会保持禁用。
- HDR to SDR 没有 CPU 回退，也不改变输出尺寸；但“直接打开 HDR 图片自动适配显示”是内置 CPU 色调映射，不依赖插件。

---

## 9. 命令行工具

ImageViewUtils 提供四个命令行工具，适合脚本和自动化处理。它们与图形界面使用同一套图像处理能力，但参数风格不同。

### 9.1 可执行文件位置

命令行工具与图形界面位于同一目录：

```text
ImageViewer/
├── ImageViewApp.exe
├── formattrans.exe
├── scale.exe
├── rotate.exe
└── imgproc.exe
```

Linux 下没有 `.exe` 后缀。

在 Windows 上使用命令行工具：

1. 打开 `ImageViewer` 目录。
2. 在地址栏输入 `powershell` 并回车，或在目录空白处按住 `Shift` 右键选择“在此处打开 PowerShell 窗口”。
3. 输入 `.\formattrans.exe --help` 查看帮助。

在 Linux 上打开终端，切换到程序目录后运行 `./formattrans --help`。

### 9.2 工具总览

| 工具 | 用途 | 输入类型 |
|------|------|----------|
| `formattrans` | 原始像素格式互转，可输出预览图 | 原始像素缓冲区，或 BMP/PPM/JPEG |
| `scale` | 原始像素图像缩放 | 原始像素缓冲区 |
| `rotate` | 原始像素图像旋转 | 原始像素缓冲区 |
| `imgproc` | 普通图片文件的格式转换、旋转、缩放 | PNG/JPEG/BMP/TIFF/WebP 等 |

`formattrans`、`scale`、`rotate` 必须显式给出输入尺寸和格式；`imgproc` 会自动识别普通图片格式，并从输出扩展名推断目标格式。

### 9.3 常用示例

```bash
# 原始像素：RGB24 -> NV12
formattrans -i input.rgb -s 1920x1080 --if RGB24 --of NV12 -o output.yuv

# 原始像素：NV12 -> BGRA，并生成 BMP 预览图
formattrans -i input.yuv -s 640x480 --if NV12 --of BGRA -o output.rgb --pic preview.bmp

# 原始像素缩放
scale -i input.rgb -s 1920x1080 --if RGB24 --os 640x480 -o output.rgb

# 原始像素旋转 90 度
rotate -i input.rgb -s 1920x1080 --if RGB24 --angle 90 -o output.rgb

# 普通图片格式转换
imgproc -i photo.jpg -o photo.webp

# 普通图片旋转并转换
imgproc -i photo.png -o photo.jpg --rotate 90

# 按宽度生成缩略图
imgproc -i photo.jpg -o thumb.jpg --width 320
```

### 9.4 常用参数

`formattrans`、`scale`、`rotate` 的通用参数：

| 参数 | 说明 |
|------|------|
| `-i, --in <file>` | 输入文件 |
| `-o, --out <file>` | 输出文件 |
| `-s, --size WxH` | 输入图像尺寸，必填 |
| `--if <FORMAT>` | 输入格式，如 `NV12`、`RGB24`、`RGBA` |
| `--hw` | 兼容保留；GPU 加速已移除，指定后仍使用 CPU |
| `--cfg <file>` | 从 INI 文件读取参数 |
| `--perf` | 结束后打印性能统计 |
| `--perf-trace <file>` | 记录性能跟踪文件，可用 Chrome 浏览器打开查看 |
| `-h, --help` | 显示帮助 |

`scale` 额外使用 `--os WxH` 指定输出尺寸。`rotate` 使用 `-a, --angle <度>`，正值为顺时针，90°/270° 时输出宽高自动交换。

`imgproc` 参数：

| 参数 | 说明 |
|------|------|
| `-i, --in <file>` | 输入图片文件，自动识别格式 |
| `-o, --out <file>` | 输出文件，扩展名决定格式 |
| `-f, --format <name>` | 目标格式：`jpeg`、`png`、`bmp`、`tiff`、`ppm`、`gif`，以及当前版本支持的 `webp`、`heif` |
| `-r, --rotate <度>` | 旋转角度 |
| `-w, --width <px>` | 目标宽度；只给宽度时保持宽高比 |
| `-h, --height <px>` | 目标高度；只给高度时保持宽高比 |
| `-s, --scale <百分比>` | 缩放百分比，范围 1–200 |
| `-v, --verbose` | 输出详细过程 |
| `-?, --help` | 显示帮助 |

> 注意：`imgproc` 中 `-h` 表示高度，不是帮助。查看帮助请使用 `-?` 或 `--help`。

### 9.5 性能统计

- 所有命令行工具均使用 CPU；`--hw` 仅为兼容保留，指定后会打印提示并回退 CPU，不会报错退出。
- `imgproc` 没有 `--hw` 参数。
- 使用 `--perf` 可以打印本次运行的性能统计，使用 `--perf-trace <file>` 可以记录性能跟踪文件。
- 如果在处理 YUV 或 RGB 原始像素时颜色异常，可以通过 `imageConfig.txt` 调整色彩矩阵（见 10.4 节）。

---

## 10. 设置、快捷键与本地文件

### 10.1 Settings 菜单

| 菜单项 | 作用 | 是否保存 |
|--------|------|----------|
| `Background > Dark/Light/Classic` | 切换界面主题 | 是，下次启动恢复 |
| `FontSize` | 选择界面字号，10–21 | 否，重启恢复默认 |
| `Language > English/中文` | 切换界面语言 | 否，重启后按系统语言重新选择 |

### 10.2 View / Debug / Plugin 菜单

- `View > Perf Stats Window`：打开 `Perf Stats` 窗口，查看程序运行时的性能统计信息。普通使用无需关注。
- `Debug > Show FPS`：在菜单栏右侧显示 FPS 和帧耗时，用于了解刷新性能。
- `Plugin`：列出已注册插件；每个插件子菜单显示加载状态、名称、版本、ABI/协议版本、沙箱 PID、能力位、各算子 on/off 与实际路径，`Reload` 可重新加载（插件运行中时禁用）。
- `Help > About ImageViewer`：查看程序版本信息。

### 10.3 快捷键与鼠标

| 操作 | 快捷键/鼠标 |
|------|-------------|
| 打开文件 | `File > Open`，或直接拖入文件/目录 |
| 退出 | `File > Quit`，或窗口关闭按钮 / `Alt+F4` |
| 最大化/还原图像窗口 | `F11` 或 `Ctrl+F`（全局，影响所有图像窗口） |
| 缩放 | 鼠标滚轮 |
| 平移 | 按住鼠标左键拖动 |
| 恢复 100% 和初始位置 | 双击鼠标左键 |
| 像素检查 | `Shift` + 鼠标左键点击图像 |
| 同步对比滚动 | 对比模式勾选 `Sync scroll` |

> `File` 菜单中的 `Ctrl+O`、`Ctrl+S` 只是菜单提示文字，当前版本没有绑定这两个快捷键。请使用菜单操作或拖拽打开文件。

### 10.4 本地文件

ImageViewer 只在程序目录或当前工作目录中保存少量配置，不会写入系统目录：

| 文件 | 说明 |
|------|------|
| `appConfig.txt` | 保存界面主题和最近打开的文件列表；退出时写入 |
| `imgui.ini` | 保存窗口布局、大小和位置，由界面框架自动维护 |
| `i18n_zh_CN.lang` | 中文界面语言文件；缺失时中文界面可能显示英文键名或方块 |
| `imageConfig.txt` | 可选。用于设置 YUV/RGB 色彩矩阵和 HDR 色调映射；普通用户无需创建 |
| `plugins/imagegl/` | 可选。imagegl 插件与许可证存放目录，不随绿色包分发 |
| 处理结果 | 由用户选择的输出目录决定 |

如果需要恢复默认界面布局，可以关闭程序后删除 `imgui.ini`。删除 `appConfig.txt` 会同时清除主题设置和最近文件列表。

如果处理 YUV/RGB 原始像素时颜色异常，可以在程序目录（通常是启动程序时的工作目录）创建 `imageConfig.txt`，写入 `yuvColorMatrix=bt709`（可选 `bt601`、`bt709`、`bt2020`），然后重启程序。普通图片处理不需要此文件。

HDR 图片（Radiance `.hdr` 和 10/12 位 PQ/HLG 的 HEIF/AVIF）会自动转为 SDR 显示，默认目标亮度 100 nit。若觉得画面过暗或过亮，可添加 `hdrtargetnits=120`、`hdrexposure=0.5`（单位 EV）或 `hdrsourcepeaknits=1000` 调整；`hdrtonemap=off` 可关闭转换（不推荐，画面可能出现严重过曝）。修改后需重启程序。

---

## 11. 常见问题

### 11.1 为什么图像加速菜单是灰的？

图像加速（Upscale to 4K、Restore、SDR to HDR、HDR to SDR）与批量后处理、批量水印都依赖 imagegl 插件，绿色包不包含插件。请把 `imagegl_plugin.dll` 和 `imagegl_plugin.lic` 放到 `<程序目录>/plugins/imagegl/`，再执行 `Image Accelerate > Reload image plugin`；`Image Accelerate` 与 `Plugin` 菜单会显示实际查找路径和失败原因。

批量格式转换、批量缩放、批量重命名、单图去噪与缩放是 CPU 实现，不需要插件。

### 11.2 为什么 Upscale to 4K 显示 “CPU bicubic fallback”？

这通常不是错误。源图如果宽度超过 1920 或高度超过 1080，就无法在 4K 范围内再放大 2 倍，Anime4K 不适用，程序会自动使用 CPU 双三次插值把图像适配到 4K 范围。结果信息会明确标注。

### 11.3 为什么 Restore 的 Start 按钮是灰的？

Restore 只支持 GPU 路径，没有 CPU 回退。插件未安装、许可证无效或显卡不支持所需 OpenGL 版本时，按钮会保持禁用，窗口顶部会显示具体原因。

### 11.4 批量转换点击 Start Convert 没有反应？

检查：

- 是否已经点击 `Scan Files`，结果表是否有文件。
- 输入目录和输出目录是否存在。
- 输入格式标签页是否与目录中的文件扩展名匹配。
- 是否在扫描后修改了设置；如果修改了，请重新 `Scan Files`。

### 11.5 批量缩放提示 “Settings changed. Scan Files again before starting.”？

这是正常的保护机制。修改输入目录、输入格式、输出目录，或原始格式的宽高后，必须重新扫描，`Start Scale` 才会启用。只修改倍率或插值不需要重新扫描。

### 11.6 输出文件在哪里？会覆盖源文件吗？

单图去噪、缩放和图像加速默认输出到源文件所在目录，并添加固定后缀（如 `_denoise`、`_x2`、`_restore`、`_4k`、`_hdr`、`_sdr`），通常不会覆盖源文件。单图格式转换默认保留原文件名，但输出路径与源文件相同时会被拒绝。批量格式转换不添加后缀，如果在同一目录输出相同格式，会覆盖源文件；建议为批量任务使用独立输出目录。

### 11.7 为什么 Ctrl+O 没有反应？

当前版本只在菜单中显示了 `Ctrl+O` 提示，并未绑定该快捷键。请使用 `File > Open` 或直接拖入文件。真正可用的全局快捷键是 `F11` 和 `Ctrl+F`。

### 11.8 图像窗口最大化后看不到窗口菜单？

最大化会隐藏图像窗口的标题栏和菜单栏。按 `F11` 或 `Ctrl+F` 还原即可重新看到菜单。

### 11.9 打开原始像素文件时提示 “Image settings required”？

说明程序无法从文件头判断格式。请在图像窗口顶部填写正确的宽、高，并选择格式。普通图片不需要这一步；只有 YUV、RGB、GRAY、BAYER 等原始数据需要。

### 11.10 中文界面显示为英文或方块？

确认 `i18n_zh_CN.lang` 位于程序目录或当前工作目录。如果系统缺少中文字体，界面文字可能显示为方块；安装中文字体后重启程序。

### 11.11 主题、字号和语言会保存吗？

- 主题会保存，下次启动恢复。
- 字号和语言只在当前运行期间生效，重启后恢复默认（语言按系统语言重新选择）。
- 最近文件列表会保存，最多 10 个。

### 11.12 SDR to HDR 的输出为什么是 AVIF？

HDR 模式固定输出 10-bit HDR10（PQ10）AVIF，文件扩展名为 `.avif`。输出尺寸与源图相同，文件名添加 `_hdr` 后缀。需要支持 HDR AVIF 的查看器或播放器才能正确显示亮度效果。

### 11.13 批量重命名可以撤销吗？

不能。点击 `Confirm Rename` 后会出现不可撤销提示，执行前请在结果表确认 `New Name`，必要时先用 `Skip Conflicts` 策略或先备份目录。

### 11.14 批量水印为什么不支持中文？

水印文字由插件内置的 ASCII 字模渲染，只接受可打印 ASCII，小写字母会按大写渲染；中文等非 ASCII 字符会被忽略。

### 11.15 帧拆分提示 “File size is not a multiple of one frame”？

说明当前宽、高、格式计算出的单帧字节数与文件大小不匹配。请先确认图像窗口顶部的 `width`、`height`、`format` 是否正确（尤其是带对齐/stride 的 YUV 格式），再重新尝试；普通带文件头的图片不支持帧拆分。

---

## 附录 A. 菜单结构

### A.1 主菜单

| 菜单 | 菜单项 |
|------|--------|
| File | Open、Save、Save As..、Recent Files、Clear Recent Files、Quit |
| Settings | Background（Dark/Light/Classic）、FontSize（10–21）、Language（English/中文） |
| View | Perf Stats Window |
| Mode | Viewer Mode、Compare Mode |
| Batch | Batch Format Trans、Batch Scale、Batch Post-process、Batch Rename、Batch Watermark (Pro) |
| Image Accelerate | Upscale to 4K、Restore、SDR to HDR、HDR to SDR、Reload image plugin（插件未就绪时显示状态与路径） |
| Plugin | 每个插件一个子菜单：加载状态、名称、版本、ABI/协议版本、沙箱 PID、能力位、逐项算子 on/off、路径、Reload |
| Debug | Show FPS、Log to File（仅 Debug 构建） |
| Help | About ImageViewer |

### A.2 图像窗口菜单

| 菜单 | 菜单项 |
|------|--------|
| View | CtrlPanel、HexPanel、InfoPanel |
| Window | MaxView（F11） |
| Operation | Format Trans、Denoise、Deblur...、Scale、Split Frames... |

图像窗口顶部右侧：宽、高、格式控件。

### A.3 其他窗口

- `About ImageViewer`：ImageViewer 版本信息和相关链接。
- `Perf Stats Window`：性能统计信息。

---

## 附录 B. 输出文件命名

| 操作 | 输出后缀 | 输出格式 | 输出位置 |
|------|----------|----------|----------|
| 单图格式转换 | 无（用户可改文件名） | 用户选择；默认源格式（可写且非原始像素时），否则 PNG | 用户选择的 Directory，默认源目录 |
| 单图去噪 | `_denoise` | `Same as source` 或用户选择 | 用户选择的 Directory，默认源目录 |
| 单图去模糊 | `_deblur` | `Same as source` 或用户选择 | 用户选择的 Directory，默认源目录 |
| 单图缩放 2x | `_x2` | `Same as source` 或用户选择 | 用户选择的 Directory，默认源目录 |
| 单图缩放 4x | `_x4` | `Same as source` 或用户选择 | 用户选择的 Directory，默认源目录 |
| 单图缩放 1/2x | `_half` | `Same as source` 或用户选择 | 用户选择的 Directory，默认源目录 |
| 单图缩放 1/4x | `_quarter` | `Same as source` 或用户选择 | 用户选择的 Directory，默认源目录 |
| 帧拆分 | 用户模板，默认 `{name}_{index}` | 与源文件相同的原始像素格式 | 用户选择的 Directory，默认源目录 |
| 批量格式转换 | 无 | 用户选择的目标格式 | 用户选择的 Output Directory |
| 批量缩放 | `_scaled` | 保留源文件扩展名 | 用户选择的 Output Directory |
| 批量后处理 | `_post` | 保留源文件扩展名 | 用户选择的 Output Directory |
| 批量重命名 | 用户模板，默认 `{name}_{index}` | 不改变格式，只改文件名 | 原目录内重命名 |
| 批量水印 | `_watermarked` | `Same as source` 或用户选择 | 用户选择的 Output Directory |
| Upscale to 4K | `_4k` | `Same as source` 或用户选择 | 用户选择的 Output Directory，留空则源目录 |
| Restore | `_restore` | `Same as source` 或用户选择 | 用户选择的 Output Directory，留空则源目录 |
| SDR to HDR | `_hdr` | 固定 `.avif`（HDR10/PQ10） | 用户选择的 Output Directory，留空则源目录 |
| HDR to SDR | `_sdr` | 默认 PNG，也可选择其他可写常规格式 | 用户选择的 Output Directory，留空则源目录 |

示例：

```text
photo.png  --Denoise-->      photo_denoise.png
photo.png  --Deblur-->       photo_deblur.png
photo.png  --Scale 2x-->     photo_x2.png
photo.png  --Scale 1/2x-->   photo_half.png
photo.jpg  --Batch Scale-->  photo_scaled.jpg
photo.jpg  --Batch Post-->   photo_post.jpg
photo.jpg  --Batch Rename--> holiday_0001.jpg
photo.jpg  --Batch Watermark--> photo_watermarked.jpg
frame.yuv  --Split Frames--> frame_0001.yuv
photo.png  --Upscale-->      photo_4k.png
photo.png  --Restore-->      photo_restore.png
photo.png  --SDR to HDR-->   photo_hdr.avif
photo.hdr  --HDR to SDR-->   photo_sdr.png
```

---

## 附录 C. 格式支持

实际可读/可写能力取决于发行版本包含的编解码器。界面中的格式下拉框会显示 `(RW)`、`(R)`、`(W)` 标记，以下为常见情况。

### C.1 常规图片格式

| 格式 | 读取 | 写入 | 说明 |
|------|:----:|:----:|------|
| PNG | 是 | 是 | 默认回退输出格式 |
| JPEG | 是 | 是 | 扩展名 jpg/jpeg/jpe/jfif |
| BMP | 是 | 是 | 扩展名 bmp/dib |
| GIF | 是 | 是 | - |
| TIFF | 是 | 是 | 扩展名 tif/tiff |
| TGA | 是 | 是 | 8-bit RGB/RGBA |
| PSD | 是 | 否 | 仅合成图，不保留图层/蒙版 |
| PPM/PGM/PBM | 是 | 是 | PNM 系列 |
| XBM/XPM | 是 | 是 | - |
| QOI | 是 | 是 | - |
| ICO/CUR | 是 | 否 | 只读图标格式 |
| ICNS | 是 | 否 | 只读 macOS 图标 |
| DDS | 是 | 否 | 未压缩 + DXT1/3/5 |
| KTX | 是 | 否 | KTX1 未压缩子集 |
| Radiance HDR | 是 | 否 | 打开时自动做 CPU 色调映射显示 |
| SVG | 是 | 否 | 按固有尺寸栅格化为 RGBA |
| WebP | 视版本 | 视版本 | 需要发行版本包含 WebP 支持 |
| HEIF/HEIC | 视版本 | 否 | 支持 8/10/12-bit 读取；仅读取 |
| AVIF | 视版本 | 视版本 | 可写 8-bit 与 10/12-bit（HDR 固定 AVIF） |
| Camera RAW | 视版本 | 否 | 需要发行版本包含 RAW 支持；仅读取 |

### C.2 只读格式

PSD、HEIC、ICO/CUR、ICNS、DDS、KTX、HDR、SVG 等只支持读取，不支持写入。PSD 仅解码合成图，不保留图层和蒙版；HEIC 当前仅支持读取；HDR 解码后用于显示或转为 SDR；SVG 在解码时栅格化为位图。QOI、GIF、TIFF 支持读写，GIF 与多页 TIFF 可读取多帧。

### C.3 原始像素格式

支持 RGB、YUV、GRAY、BAYER 系列的多种原始格式，例如 RGB24、RGBA、BGRA、NV12、I420、YUY2、Y8 等。这类文件没有文件头：

- 打开时必须手动填写宽、高和格式。
- 作为输出格式时，生成的文件也没有文件头，需要记录宽高和格式才能再次打开。
- 批量转换/批量缩放的 `YUV/RGB` 标签页需要手动填写宽、高并选择格式。

---

## 附录 D. 相关文档

- [隐私策略](privacy-policy.md)
- [ImageViewUtils 命令行工具使用说明](imageviewutils-guide.md)
