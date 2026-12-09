# 介绍

`ImageView` 是 ImageViewer 的 CPU 图像核心静态库，提供 `Mat` 容器、原始像素格式（YUV / RGB / GRAY / BAYER）定义与色彩转换、普通图片编解码、元数据读取、HDR 色调映射与 SVG 栅格化。

本文件说明**原始像素格式**（raw 像素 dump）的枚举与内存布局。普通图片格式（PNG / JPEG / TIFF / WebP / HEIF / AVIF / QOI / DDS / KTX / HDR / SVG 等）的读写能力见下文「普通图片格式」一节，API 细节见 `doc/imageviewlib-api.md`。

GPU 图像处理不在本库：`imagegl-plugin` 仓库以进程外插件形式提供，本库只包含 CPU 实现。

# 原始像素格式

# 软件支持格式
## YUV系列图像格式
| 图像格式(format) | 占用物理空间(bits)/像素(pix) | 有效物理空间(bits)/像素(pix)  | 使用平面（planes）|图像格式类型（format type）| 说明(description)|
|--|--|--|--|--|--|
| YUV | 24 |24  |1  |YUV444 |libva中不存在此格式，仅此提及而已|
| AYUV | 32 |32 |1 |YUV444 |packet格式，按照A、Y、U、V的顺序排布|
| 444P| 24 |24  |3 |YUV444 |三个平面分别保存Y、U、V数据|
| YV24| 24 |24  |3 |YUV444 |三平面分别保存Y,V,U数据|
| YV32| 32 |32  |4|YUV444  |四平面分别保存Y,V,U和A数据|
| Y410| 32 |32  |1|YUV444  |0x30313459|每个像素是四字节小端值，A,V,Y,U分别位于值的[31:30], [29:20], [19:10], [9:0]位上|
| Y416| 64 |64  |1 |YUV444 |0x36313459|每个像素采样顺序位A,V,Y,U,每个分量占用16位||
| YUY2| 16|16|1|YUV422 |none|
| VYUY| 16|16|1|YUV422 |none|
| YVYU| 16|16|1|YUV422  |none|
| P208| 16|16|2|YUV422  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| 422H| 16|16|3|YUV422  |三平面分别保存Y,U,V数据||
| Y210| 32|20|1|YUV422  |采样顺序为Y,U,Y,V,每个分量占用16位，但低6位被忽略|
| Y216| 32|32|1|YUV422  |采样顺序为Y,U,Y,V,每个分量占用16位|
| YV16| 16|16|3|YUV422  |三平面分别保存Y,V,U数据|
| NV16| 12|12|2|YUV422  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| NV61| 12|12|2|YUV422  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（V,U）数据对|
| P010| 32|20|2|YUV420  |每个采样数据为16位小端数据，低六位被忽略，两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| P016| 32|32|2|YUV420  |每个采样数据为16位小端数据，两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| NV12| 12|12|2|YUV420  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| NV21| 12|12|2|YUV420  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（V,U）数据对|
| YV12| 12|12|3|YUV420  |三平面分别保存Y,V,U数据|
| I420（IYUV）| 12|12|3|YUV420|三平面分别保存Y,U,V数据|
| I010| 24|15|3|YUV420  |每个采样数据为16位小端数据，低六位被忽略，三平面分别保存Y,V,U数据|
| 422V| 16|16|3|YUV440 |三平面分别保存Y,U,V数据|
| NV11| 12|12|2|YUV411  |两个平面分别保存，第一个平面保存Y数据,第二平面保存（U,V）数据对|
| 411P| 12|12|3|YUV411  |三平面分别保存Y,U,V数据|
| 411R| 12|12|3|YUV411  |三平面分别保存Y,U,V数据，但是每个第四行为全亮度数据|
| NV12_TILED4x2 | 12|12|2|YUV420|NV12 的 Morton Swizzle 变体，tile 大小 4x2，宽高必须能被 tile 整除，详见下文「NV12 Tiled 格式说明」|
| NV12_TILED8x4 | 12|12|2|YUV420|同上，tile 大小 8x4，宽高必须能被 tile 整除|
| NV12_TILED16x8 | 12|12|2|YUV420|同上，tile 大小 16x8，宽高必须能被 tile 整除|
| NV12_TILED32x16 | 12|12|2|YUV420|同上，tile 大小 32x16，宽高必须能被 tile 整除|
| NV12_TILED64x32 | 12|12|2|YUV420|同上，tile 大小 64x32，宽高必须能被 tile 整除|
| NV12_TILED128x64 | 12|12|2|YUV420|同上，tile 大小 128x64，宽高必须能被 tile 整除|
| NV12_TILED2x2 | 12|12|2|YUV420|Padded 变体，tile 大小 2x2，允许宽高不能被 tile 整除（不足部分在 tile 内 padding）|
| NV12_TILED4x4 | 12|12|2|YUV420|同上，tile 大小 4x4|
| NV12_TILED8x8 | 12|12|2|YUV420|同上，tile 大小 8x8|
| NV12_TILED16x16 | 12|12|2|YUV420|同上，tile 大小 16x16|
| NV12_TILED32x32 | 12|12|2|YUV420|同上，tile 大小 32x32|
| NV12_TILED64x64 | 12|12|2|YUV420|同上，tile 大小 64x64|
| NV12_TILED128x128 | 12|12|2|YUV420|同上，tile 大小 128x128|

### NV12 Tiled 格式说明

NV12 Tiled 是标准 NV12（YUV420、8bit）的分块 Morton Swizzle 变体，用于改善 GPU/硬件访问的局部性。整个图像内存由 **Y 平面**和 **UV 平面**两个连续区域组成，UV 平面紧跟在 Y 平面之后，二者之间无额外对齐。

#### 1. Tile 划分

- 图像按 tile 大小 `bw x bh`（如 16x8）划分为 tile 网格：
  - `tilesX = ceil(width / bw)`，`tilesY = ceil(height / bh)`
- tile 网格向 2 的幂扩展：
  - `allocX = 2^ceil(log2(tilesX))`，`allocY = 2^ceil(log2(tilesY))`
- **非 Padded 系列**（4x2、8x4、16x8、32x16、64x32、128x64）要求宽高必须能被 tile 整除，否则尺寸计算与读写返回错误。
- **Padded 系列**（2x2、4x4、8x8、16x16、32x32、64x64、128x128）允许宽高不能被 tile 整除，边缘不足一个 tile 的部分在 tile 内部以 padding 补齐（padding 字节不携带有效数据）。

以 10x10 图像、4x4 tile（Padded）为例：实际占 3x3 个 tile，网格扩展为 4x4，边缘 tile 与扩展网格内空白位置均为 padding：

```
            tx=0      tx=1      tx=2      tx=3 (allocX=4)
       ┌─────────┬─────────┬─────────┬─────────┐
 ty=0  │  有效   │  有效   │部分有效 │ padding │
       ├─────────┼─────────┼─────────┼─────────┤
 ty=1  │  有效   │  有效   │部分有效 │ padding │
       ├─────────┼─────────┼─────────┼─────────┤
 ty=2  │ 部分有效│ 部分有效│部分有效 │ padding │   该行只有 2 像素高
       ├─────────┼─────────┼─────────┼─────────┤
 ty=3  │ padding │ padding │ padding │ padding │   (allocY=4 扩展行)
       └─────────┴─────────┴─────────┴─────────┘
```

#### 2. 两级 Morton Swizzle

每个平面内部都采用两级 Morton（Z-order）排布：

- **tile 之间**：tile 按 `Morton(tx, ty)` 顺序排布
- **tile 内部**：像素（或 UV 像素对）同样按 Morton 顺序排布

Morton 编码采用广义 2D 交错编码：地址位 `2k` 承载 x 的第 k 位，地址位 `2k+1` 承载 y 的第 k 位，由 `mortonEncode2D(x, y, xBits, yBits)` 实现；当网格为正方形 2 次幂（`xBits == yBits`）时即为标准 Morton 序。

4x4 网格的 Morton 序号如下（行=ty/y，列=tx/x），即 Z-order 曲线：

```
          x=0   x=1   x=2   x=3
       ┌─────┬─────┬─────┬─────┐
 y=0   │  0  │  1 ─┼─→ 4 │  5  │
       │  ↓  ╲     │     │     │
 y=1   │  2  │  3  │  6 ─┼─→ 7 │
       ├─────┼─────┼─────┼─────┤
 y=2   │  8  │  9  │ 12  │ 13  │
       │     │     │     │     │
 y=3   │ 10  │ 11  │ 14  │ 15  │
       └─────┴─────┴─────┴─────┘
```

该编号在两级中含义相同：

- **tile 级**：网格中的数字是 tile 的 Morton 序号，tile 线性基址 = 序号 × tileBytes（Y）或序号 × tileBytes/2（UV）
- **像素级**：tile 中的数字是该像素在 tile 内的字节偏移（Y tile）；UV tile 中则是 UV 对序号，字节偏移 = 序号 × 2

#### 3. 地址计算

对图像像素坐标 `(x, y)`：

```
tx      = x / bw,  ty = y / bh          // tile 坐标
xInTile = x % bw,  yInTile = y % bh     // tile 内坐标

tileBytes    = bw * bh
yPlaneBytes  = allocX * allocY * tileBytes
```

- Y 平面：

```
yOffset = Morton(tx, ty, gridXBits, gridYBits) * tileBytes
        + Morton(xInTile, yInTile, blockXBits, blockYBits)
```

- UV 平面（YUV420，色度在水平、垂直方向各 2:1 下采样；每个 UV tile 含 (bw/2)x(bh/2) 个像素对，每对内 U、V 字节连续）：

```
uvOffset = yPlaneBytes
         + Morton(tx, ty, gridXBits, gridYBits) * (tileBytes / 2)
         + Morton(xInTile/2, yInTile/2, blockXBits-1, blockYBits-1) * 2
         // U 位于 uvOffset，V 位于 uvOffset + 1
```

#### 4. 内存总大小

```
yPlaneBytes = allocX * allocY * bw * bh
totalBytes  = yPlaneBytes + yPlaneBytes / 2
```

总大小与普通 NV12 同口径（12 bits/像素，按扩展后的 tile 网格计）。例如：

- 48x16、16x8 tile：`tilesX=3, tilesY=2 → allocX=4, allocY=2`，大小 `4*2*16*8*3/2 = 1536` 字节
- 10x10、4x4 tile（Padded）：`tilesX=3, tilesY=3 → allocX=4, allocY=4`，大小 `4*4*16*3/2 = 384` 字节

#### 5. 内存布局示意

整体为两个连续平面：

```
 偏移 0 ┌──────────────────────────────┐
        │        Y 平面 (yPlaneBytes)  │   tile 间 Morton，tile 内像素 Morton
        ├──────────────────────────────┤
        │       UV 平面 (yPlaneBytes/2)│   tile 间 Morton，tile 内 UV 对 Morton
        └──────────────────────────────┘
```

单个 Y tile（以 4x4 为例，共 16 字节，数字为 tile 内字节偏移）：

```
            x=0  x=1  x=2  x=3
       ┌─────┬─────┬─────┬─────┐
 y=0   │  0  │  1  │  4  │  5  │
 y=1   │  2  │  3  │  6  │  7  │
 y=2   │  8  │  9  │ 12  │ 13  │
 y=3   │ 10  │ 11  │ 14  │ 15  │
       └─────┴─────┴─────┴─────┘
        每格 1 字节，存放一个 Y 采样
```

单个 UV tile（2x2 个 UV 对，共 8 字节；每对内 U、V 字节连续）：

```
            x 对=0       x 对=1
       ┌────────────┬────────────┐
 y对=0 │ U00 │ V00  │ U10 │ V10  │
       │偏移 0,1    │偏移 2,3    │
       ├────────────┼────────────┤
 y对=1 │ U01 │ V01  │ U11 │ V11  │
       │偏移 4,5    │偏移 6,7    │
       └────────────┴────────────┘
```

完整实例：8x8 图像、4x4 tile → 2x2 tile 网格，共 96 字节（数字为缓冲区绝对字节偏移）：

```
 ┌─────────────── Y 平面 0..63 ───────────────┬───────────── UV 平面 64..95 ──────────────┐
 │ tile(0,0) │ tile(1,0) │ tile(0,1) │ tile(1,1) │ tile(0,0) │ tile(1,0) │ tile(0,1) │ tile(1,1) │
 │ Y 0..15   │ Y 16..31  │ Y 32..47  │ Y 48..63  │ UV 64..71 │ UV 72..79 │ UV 80..87 │ UV 88..95 │
 └────────────────────────────────────────────┴────────────────────────────────────────────┘
   每格 11 列；上方 8 个 tile 的 Morton 序号依次为 0,1,2,3 (Y) 与 0,1,2,3 (UV)
```

例如像素 (4,0) 位于 tile(1,0)、tile 内 (0,0)：Y 在偏移 **16**，其 U/V 在偏移 **72/73**；像素 (0,0) 的 Y 在 **0**，U/V 在 **64/65**。

## RGB系列图像格式
| 图像格式(gotmat) | 占用物理空间(bits)/像素(pix) | 有效物理空间(bits)/像素(pix)  | 使用平面（planes）| 说明(description)|
|--|--|--|--|--|
| RGB24| 24 |24  |1  | 像素的数据顺序为R,G,B，每个分量占8位|
| BGR24| 24 |24  |1  | 像素的数据顺序为B,G,R，每个分量占8位|
| RGBA| 32 |32  |1  | none|
| BGRA| 32 |32  |1  | none|
| ARGB| 32 |32  |1  | none|
| ABGR| 32 |32  |1  | none|
| RGBX| 32 |24  |1  | 像素的数据顺序为R,G,B,X，每个分量占8位，X代表无效数据，但占用空间|
| BGRX| 32 |24  |1  | 像素的数据顺序为B,G,R,X，每个分量占8位，X代表无效数据，但占用空间|
| XRGB| 32 |24  |1  |像素的数据顺序为X,R,G,B，每个分量占8位，X代表无效数据，但占用空间|
| XBGR| 32 |24  |1  |像素的数据顺序为X,B,G,R，每个分量占8位，X代表无效数据，但占用空间|
| RGBP| 24 |24  |3  | 三个平面分别包含R,G,B数据|
| BGRP| 24 |24  |3  |三个平面分别包含B,G,R数据|
| RGB565| 16 |16  |1 | R,G,B的数据分别位于[15:11], [10:5],[4:0]位上|
| BGR565| 16 |16  |1 | B,G,R的数据分别位于[15:11], [10:5],[4:0]位上|
| ARGB64| 64 |64  |1 | 像素的数据顺序为A,R,G,B，每个分量占16位|
| ABGR64| 64 |64  |1 |像素的数据顺序为A,B,G,R，每个分量占16位|
| AR30| 32 |32  |1  | 像素的数据顺序为A,R,G,B，数据占用[31:30],[29:20], [19:10],[9:0]|
| AB30| 32 |32  |1  |像素的数据顺序为A,B,G,R，数据占用[31:30],[29:20], [19:10],[9:0]|
| ARGB4| 16 |16  |1  | A4R4G4B4，每个分量占4位|
| XRGB4| 16 |16  |1  | X4R4G4B4，X为无效数据，每个有效分量占4位|
| A1RGB5| 16 |16  |1  | A1R5G5B5，按 A,B,G,R 由高到低排布|
| X1RGB5| 16 |16  |1  | X1R5G5B5，X为无效数据，按 X,B,G,R 由高到低排布|

## GRAY系列图像格式
| 图像格式(gotmat) | 占用物理空间(bits)/像素(pix) | 有效物理空间(bits)/像素(pix)  | 使用平面（planes）| 说明(description)|
|--|--|--|--|--|
| Y16| 16 |16  |1 | 单通道 16 位灰度|
| Y8| 8 |8  |1 | 单通道 8 位灰度，别名 `gray`|
| Y800| 8 |8  |1 | 单通道 8 位灰度，别名 `y800`|

## BAYER系列图像格式
| 图像格式(gotmat) | 占用物理空间(bits)/像素(pix) | 有效物理空间(bits)/像素(pix)  | 使用平面（planes）| 说明(description)|
|--|--|--|--|--|
| BAYER8_RGGB| 8 |8  |1 | none|
| BAYER8_GRBG| 8 |8  |1 | none|
| BAYER8_BGGR| 8 |8  |1 | none|
| BAYER8_GBRG| 8 |8  |1 | none|
| BAYER10_RGGB| 16 |10  |1 | none|
| BAYER10_GRBG| 16 |10  |1 | none|
| BAYER10_BGGR| 16 |10  |1 | none|
| BAYER10_GBRG| 16 |10  |1 | none|
| BAYER12_RGGB| 16 |12  |1 | none|
| BAYER12_GRBG| 16 |12  |1 | none|
| BAYER12_BGGR| 16 |12  |1 | none|
| BAYER12_GBRG| 16 |12  |1 | none|
| BAYER16_RGGB| 16 |16  |1 | none|
| BAYER16_GRBG| 16 |16  |1 | none|
| BAYER16_BGGR| 16 |16  |1 | none|
| BAYER16_GBRG| 16 |16  |1 | none|

## 普通图片格式

普通图片格式（`Format::IsNormalFormat`，即 `ImgFormat <= IMAGE_FORMAT_NORMAL_MAX`）由 `Image::ImRead` / `Image::ImWrite` 处理，`Image::ImProbe` 只解析文件头以取得宽高、通道与格式。

| 格式 | 读 | 写 | 说明 |
|------|----|----|------|
| PNG / JPEG / BMP / TGA / PPM / PGM / PBM / XBM / XPM | ✅ | ✅ | stb 与内置编码器；JPEG 固定质量 80 |
| GIF | ✅ | ✅ | 可读多帧（含帧延时），写入单帧 |
| TIFF | ✅ | ✅ | 多页 TIFF 视为多帧；TinyTIFF 实现 |
| WebP | ✅ | ✅ | libwebp，支持有损/无损解码 |
| QOI | ✅ | ✅ | 内置实现 |
| HEIF / HEIC | ✅ | ❌ | libheif + libde265，仅解码（含 10/12 位） |
| AVIF | ✅ | ✅ | aom 编码，支持 8 位与 10/12 位 |
| Camera RAW | ✅ | ❌ | LibRaw，按 16 位线性数据解码 |
| ICO / CUR | ✅ | ❌ | 取最大尺寸图层 |
| ICNS | ✅ | ❌ | Apple 图标容器 |
| DDS | ✅ | ❌ | 未压缩与 DXT1/DXT3/DXT5 |
| KTX | ✅ | ❌ | KTX1 未压缩子集 |
| Radiance HDR | ✅ | ❌ | RGBE，读入后按 `imageConfig.txt` 做色调映射 |
| PSD | ✅ | ❌ | 合成图（合并图层） |
| SVG | ✅ | ❌ | nanosvg 按固有尺寸栅格化为 RGBA |

元数据：`Image::ImReadMetaData` 只解析元数据不解码像素，覆盖 JPEG/PNG/TIFF（EXIF）、WebP、GIF、HEIF/AVIF 与 Camera RAW。

## 相关文档

- `doc/imageviewlib-api.md`：完整 API（`Mat`、`ImageBuffer`、格式转换、缩放/旋转/降噪、HDR、元数据）。
- `doc/imageviewer-features.md`：面向用户的功能清单。
- `doc/build-guide.md`：编译与打包。
