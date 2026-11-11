# ImageViewer 使用说明书

## 概述

ImageViewer 是一款基于 OpenGL 和 Dear ImGui 的跨平台图像查看与格式转换工具。支持 50 余种图像格式的查看、像素数据分析和格式互转，提供图像查看、对比分析、批量格式转换、批量缩放、超分、修复（Anime4K）和 SDR 转 HDR 七种工作模式。

## 快速开始

### Windows 平台

直接运行 `ImageViewApp.exe`，无需安装。

### Linux 平台

编译后运行：
```bash
./ImageViewApp
```

### 打开图像

- **菜单栏** → **File** → **Open**（或快捷键 `Ctrl+O`），选择图像文件
- **拖拽文件**：直接将图像文件或文件夹拖入程序窗口
- **最近文件**：**File** → **Recent Files** 中列出最近打开的 10 个文件

### 基本查看流程

1. 打开图像后，自动弹出图像窗口和设置窗口
2. 在设置窗口中设置正确的 **宽度(Width)**、**高度(Height)** 和 **格式(Format)**
3. 图像即显示在图像窗口中

> 对于 JPEG、PNG、BMP、TIFF、WebP、GIF、PPM、PGM、PBM、XBM、XPM 等标准格式，系统会自动探测尺寸和格式参数，无需手动设置。
> 对于 YUV、RGB 原始数据格式，需要根据文件实际情况手动设置正确的宽度、高度和格式。

---

## 界面布局

### 主菜单栏

| 菜单 | 功能 |
|------|------|
| **File** | 打开文件、保存（占位）、最近文件列表、退出 |
| **Settings** | 界面主题（暗色/亮色/经典）、字体大小、语言(English/中文) |
| **View** | 显示/隐藏性能统计窗口 |
| **Mode** | 切换 Viewer Mode（查看模式）和 Compare Mode（对比模式） |
| **Batch** | 批量格式转换（Batch Format Trans）、批量缩放（Batch Scale）；基础版置灰，并显示 Upgrade to Pro... |
| **Image Accelerate** | 超分（Upscale to 4K）、修复（Restore）、SDR 转 HDR；基础版置灰，并显示 Upgrade to Pro... |
| **Debug** | 显示 FPS、日志输出（仅 Debug 构建）；性能统计/跟踪在 Perf Stats 窗口内操作 |
| **Help** | 关于 ImageViewer、License / Activate Pro 激活窗口 |

### 图像窗口（Viewer Mode）

每个打开的图像文件独立显示在一个窗口中，包含：

**菜单栏：**
- **View** → CtrlPanel（控制面板）、HexPanel（十六进制数据查看器）
- **Window** → MaxView（全屏 F11/Ctrl+F）
- **Operation** → Format Trans（格式转换）、Denoise（去噪）、Scale（缩放）

**图像操作：**
- **滚轮缩放**：鼠标滚轮放大/缩小图像
- **拖拽平移**：按住鼠标左键拖拽平移图像
- **像素探查**：按住 `Shift` + 鼠标左键点击，查看该像素的坐标和 RGB 值
- **全屏模式**：按 `F11` 或 `Ctrl+F` 切换全屏

### 设置窗口（Setting Window）

位于图像窗口右侧，用于设置：
- **宽度(Width)**：图像宽度（像素）
- **高度(Height)**：图像高度（像素）
- **格式(Format)**：下拉菜单选择图像格式，支持 50 余种格式

### 控制面板（CtrlPanel）

勾选 **View** → **CtrlPanel** 打开，显示：
- 启用/禁用缩放和平移
- 保持宽高比
- 重置缩放/平移
- 纹理尺寸、显示尺寸、缩放比例、平移偏移量、鼠标坐标

可直接点击窗口标题栏关闭按钮隐藏；关闭后 View 菜单的勾选状态同步取消。

### 十六进制数据查看器（HexPanel）

勾选 **View** → **HexPanel** 打开，以十六进制和 ASCII 方式查看图像的二进制数据，支持数据搜索。也可通过窗口标题栏关闭按钮隐藏，View 菜单勾选状态会同步取消。

### 格式转换窗口（Format Trans）

勾选 **Operation** → **Format Trans** 打开，将当前图像转换为其他格式：
1. 选择目标格式
2. 设置输出路径和文件名
3. 点击 **Image Trans** 按钮执行转换

### 去噪窗口（Denoise）

勾选 **Operation** → **Denoise** 打开：

- **Algorithm**：Average（均值）/ Median（中值）/ Gaussian（高斯）
- **Output Format**：目标格式，默认与源图相同
- **Directory**：输出目录，默认为源图目录
- 点击 **Start Denoise** 开始，运行中可 **Cancel**
- 输出文件名为 `<名称>_denoise.<扩展名>`

专业版下，均值/中值在大尺寸 RGBA 图像上会优先尝试 GPU，失败回退 CPU；高斯始终使用
CPU，基础版强制使用 CPU。关闭窗口不会中断已经开始的任务。

### 缩放窗口（Scale）

勾选 **Operation** → **Scale** 打开：

- **Factor**：2x / 4x / 1/2x / 1/4x
- **Target Size**：按倍率计算的目标尺寸，超限时禁用开始按钮
- **Output Format**：目标格式，默认与源图相同
- **Directory**：输出目录，默认为源图目录
- 点击 **Start Scale** 开始，运行中可 **Cancel**
- 输出后缀：`_x2` / `_x4` / `_half` / `_quarter`

底层调用 `Image::ImScale`；专业版下由库决定 GPU/CPU 路径，基础版强制使用 CPU。
关闭窗口不会中断任务。

---

## 批量格式转换（Batch Format Trans）

通过顶层菜单 **Batch** → **Batch Format Trans** 切换进入批量格式转换模式。

### 输入设置（Src Settings）

顶部选项卡选择输入文件类型：
- **JPEG / PNG / TIFF / WebP**：选择对应格式的输入目录
- **YUV/RGB**：除输入目录外，还需设置宽度、高度和具体格式

### 输出设置（Dst Settings）

- **Output Directory**：输出目录
- **Output Format**：下拉选择目标格式

### 操作步骤

1. 选择输入格式选项卡，点击 **Browse** 选择输入目录
2. 设置输出目录和输出格式
3. 点击 **Scan Files** 扫描输入目录中的文件
4. 确认文件列表无误后，点击 **Start Convert** 开始批量转换
5. 转换过程中可点击 **Cancel** 取消

### 转换结果

转换结果以表格形式显示，包含：
- 文件名、输入/输出路径
- 转换状态（成功/失败/进行中）
- 支持滚动查看

---

## 批量缩放（Batch Scale）

通过顶层菜单 **Batch** → **Batch Scale** 切换进入批量缩放模式。

### 源文件设置（Src Settings）

顶部选项卡选择输入文件类型：
- **JPEG / PNG / TIFF / WebP**：选择对应格式的输入目录
- **YUV/RGB**：除输入目录外，还需设置宽度、高度和具体格式

### 缩放设置

- **Target Width / Target Height**：目标宽度和高度（1–16384）
- **Interpolation**：最近邻 / 双线性 / 双三次插值

### 输出设置（Dst Settings）

- **Output Directory**：输出目录
- 输出命名规则：`<名称>_scaled.<原扩展名>`（与输入格式相同）

### 操作步骤

1. 选择输入格式选项卡，点击 **Browse** 选择输入目录
2. 设置目标尺寸和插值方式，设置输出目录
3. 点击 **Scan Files** 扫描输入目录中的文件
4. 确认后点击 **Start Scale** 开始批量缩放
5. 缩放过程中可点击 **Cancel** 取消

---

## 图像加速模式（Image Accelerate，超分、修复与 HDR）

主菜单 **Image Accelerate** 提供三个单图 GPU 处理功能。

### 超分（Upscale to 4K）

通过 **Image Accelerate** > **Upscale to 4K** 切换到超分模式。该模式将单张
图像通过 Anime4K GPU 流水线放大到 4K，内部走公开接口 `ImageGL::GlScale`，不使用
CPU 的 `ImScale`。

1. 点击 **Browse** 选择输入图像（仅支持带文件头的常规格式）
2. 查看源图尺寸与按 4K 边界等比计算的目标尺寸
3. 选择 Anime4K 预设（hq-a/hq-b/hq-c/hq-d/fast-a/fast-b/fast-c/fast-d，默认 hq-a；
   -d 为"放大+降噪"档，首级使用 Upscale+Denoise CNN 模型）
4. 设置输出目录（留空则输出到源图所在目录）和输出格式（默认与源图相同）
5. 点击 **Start Upscale** 开始，完成后显示输出路径

输出文件名为 `<名称>_4k.<原扩展名>`。目标小于 2 倍时（源图大于 1080p）将自动
使用 CPU 双三次回退；仅灰度和 YUV/RGB 系列原始格式暂不支持。

### 修复（Restore）

通过 **Image Accelerate** > **Restore** 切换到修复模式。使用 Anime4K Restore shader 在
GPU 上对单张图像做**同尺寸**修复增强（减轻压缩伪影、模糊），不改变图像尺寸：

1. 点击 **Browse** 选择输入图像（仅支持带文件头的常规格式）
2. 选择修复档位（CNN VL/L/M、CNN Soft VL/M、GAN UL，默认 CNN VL）
3. 设置输出目录（留空则输出到源图所在目录）和输出格式（默认与源图相同）
4. 点击 **Start Restore** 执行修复，完成后显示输出路径

输出文件名为 `<名称>_restore.<原扩展名>`。修复为纯 GPU 操作（无 CPU 回退），
需要 OpenGL 3.3 及以上环境；灰度和 YUV/RGB 系列原始格式暂不支持。

### SDR 转 HDR（SDR to HDR）

通过 **Image Accelerate** > **SDR to HDR** 切换到 HDR 转换模式。使用 BT.709 → BT.2020
色彩转换和 PQ（ST 2084）编码，将 SDR 图像转换为 10-bit HDR10（PQ10）AVIF：

1. 点击 **Browse** 选择输入图像（仅支持带文件头的常规格式）
2. 调整 HDR 参数：SDR 白点亮度、漫反射白亮度、峰值亮度、高光拐点与高光伽马
3. 设置 AVIF 编码质量与编码速度
4. 设置输出目录（留空则输出到源图所在目录）
5. 点击 **Start SDR to HDR** 开始，完成后显示输出路径

输出文件名为 `<名称>_hdr.avif`，固定为 10-bit HDR10 AVIF（BT.2020/PQ、全范围），
并写入 ST 2086 母版显示信息。该功能为纯 GPU 转换（无 CPU 回退），需要 OpenGL 3.3
及以上环境，且构建时需启用 libheif 与 AV1 编码器；不可用时面板会给出提示并禁用开始按钮。

---

## 支持的图像格式

### 标准格式（Normal Format）
JPEG、PNG、BMP、GIF、TIFF、WebP、HEIF、AVIF、PPM、PGM、PBM、XBM、XPM

### YUV 系列
YUV、AYUV、444P、YV24、YV32、Y410、Y416、YUY2、VYUY、YVYU、P208、422H、Y210、Y216、YV16、NV16、NV61、P010、P016、NV12、NV21、YV12、I420、I010、422V、NV11、411P、411R

### RGB 系列
RGB24、BGR24、RGBA、BGRA、ARGB、ABGR、RGBX、BGRX、XRGB、XBGR、RGBP、BGRP、BGR565、RGB565、ARGB64、ABGR64、AR30、AB30、ARGB4、XRGB4、A1RGB5、X1RGB5

### 灰度系列（GRAY）
Y16、Y8、Y800

### Bayer 原始数据系列（RAW）
BAYER8_RGGB、BAYER8_GRBG、BAYER8_BGGR、BAYER8_GBRG、BAYER10_RGGB、BAYER10_GRBG、BAYER10_BGGR、BAYER10_GBRG、BAYER12_RGGB、BAYER12_GRBG、BAYER12_BGGR、BAYER12_GBRG、BAYER16_RGGB、BAYER16_GRBG、BAYER16_BGGR、BAYER16_GBRG

---

## 快捷键

| 快捷键 | 功能 |
|--------|------|
| `Ctrl+O` | 打开文件（提示文本，程序当前未绑定该快捷键） |
| `Ctrl+S` | 保存（占位，未实现） |
| `Alt+F4` | 退出程序（由操作系统处理） |
| `F11` / `Ctrl+F` | 图像窗口全屏/还原 |
| `Shift` + 鼠标左键 | 像素探查 |
| 鼠标滚轮 | 放大/缩小图像 |
| 鼠标左键拖拽 | 平移图像 |

---

## 设置

### 背景（Background）
菜单 **Settings** → **Background**，选择整体界面主题 **Dark** / **Light** / **Classic**。
选择立即生效，并保存到当前工作目录的 `appConfig.txt`（与最近文件列表合并为同一份配置），重启后保留。

### 字体大小（FontSize）
菜单 **Settings** → **FontSize**，调整界面字体大小。

### 语言（Language）
菜单 **Settings** → **Language**，切换 **English** / **中文**。

---

## 调试与日志

### 显示 FPS
菜单 **Debug** → **Show FPS**，在菜单栏右侧显示帧率。

### 性能统计与跟踪
菜单 **View** → **Perf Stats Window** 打开性能窗口：
- 勾选 **Enable Perf Stats** 开启/关闭统计采集；
- 勾选 **Export to File** 开始/停止记录 `perf_trace.json`（可在 ui.perfetto.dev 打开）；
- **Reset** 清空事件列表并重置序号。

任一开关开启后，每次计时都会记录一条事件。窗口表格按时间顺序显示
`Index / Name / Start / End / Duration (ms)`，起止时间为本地墙钟 `HH:MM:SS.mmm`。
事件缓冲保留最近 4096 条，窗口展示最近 512 条。

### 日志输出到文件
菜单 **Debug** → **Log to File**（仅 Debug 构建可见），将日志输出到 `app_debug.log`。

---

## 编译与调试

### 编译
```bash
cd 项目目录
cmake -B build
cmake --build build
```

### 调试
```bash
cd 运行程序目录
gdb --args ./ImageViewApp
```

### Linux 平台
使用方法与 Windows 一致，确保系统已安装 OpenGL 3.0+ 和 GLFW 依赖。