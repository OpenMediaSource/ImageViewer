# ImageViewLib 公开 API 使用说明

本文说明 `ImageViewLib` 对外提供的 C++ 接口：图像容器、格式体系、文件读写、格式转换、缩放/旋转/降噪、逐像素访问、HDR 色调映射、EXIF 元数据、日志与性能统计。示例代码默认包含：

```cpp
#include "image.h"          // Image::Mat 与 Im* 高层 API
#include "imagebuffer.h"    // Image::ImageBuffer（零拷贝像素缓冲区）
#include "imageformat.h"    // Format::ImgFormat 与格式工具
#include "imagedefines.h"   // ImageError 错误码
```

构建目标为静态库 `ImageView`，C++ 标准为 C++17。本库没有跨模块的导出宏，属于源码级 API，按上面的头文件直接包含即可。

## 1. 模块与头文件

| 头文件 | 命名空间 | 主要内容 |
| --- | --- | --- |
| `common/imagedefines.h` | 全局 | `ImageError` 错误码、`ImageErrorToString()` |
| `common/imagebuffer.h` | `Image` | `ImageBuffer` 零拷贝 8/16 位缓冲区、stride 与共享存储 |
| `common/imagecolorinfo.h` | `Image` | NCLX 颜色信息与 HDR 元数据（色域、传递函数、母版亮度） |
| `image/image.h` | `Image` | `Mat`、`Rect`、`MatDepth`、`MatCsTransFlags`、`Im*` 高层 API、`ImReadMetaData()` |
| `image/imageformat.h` | `Format` | `ImgFormat` 枚举、格式分类/尺寸/能力查询 |
| `image/imagepixel.h` | `Pixel` | `PixValue`/`PixPos`、逐像素读写 |
| `image/imagemetadata.h` | `Image` | `ImageMetadata`、`ExifData`、`GpsData` 数据模型 |
| `process/imageprocess.h` | `ImageProcess` | 缩放、旋转、降噪、水印及选项结构 |
| `process/imagecommon.h` | `ImageProcess` | 缓冲区校验、采样、像素读写辅助 |
| `process/imagefmttrans.h` | 全局 | RGB/YUV/RAW/BAYER 互转 |
| `process/imagecstrans.h` | 全局 | `RGBToXYZConverter`（sRGB↔XYZ） |
| `process/imagecolormatrix.h` | `ImageProcess` | YUV 色彩矩阵选择与 HDR 选项解析 |
| `utils/imageeval.h` | `ImageUtils` | 直方图、PSNR |
| `utils/imageutils.h` | `ImageUtils` | 路径/文件大小/MD5/时间 |
| `utils/md5.h` | 全局 | MD5 摘要实现 |
| `utils/log.h` | 全局 | 日志级别、输出模式、`LOGI` 等宏 |
| `utils/perfstat.h` | `ImageUtils` | 计时统计、Perfetto/Chrome trace |
| `io/imageio.h` | `ImageIO` | 底层 `ImageReader` / `ImageWriter`，支持 `ImageBuffer` 零拷贝读写与 `ReadFrame16()` |
| `io/imageinfo.h` | `ImageIO` | 头部探测 `Parse()`（只读文件头） |
| `io/imagemetareader.h` | `ImageIO` | JPEG/PNG/TIFF 的 EXIF/GPS 容器扫描 |
| `io/imagehdr.h` | `ImageHdr` | Radiance 解码、PQ/HLG 样本读取与 CPU 色调映射 |
| `io/imagesvg.h` | `ImageSvg` | 基于 nanosvg 的 SVG 栅格化 |

> GPU/OpenGL 模块（`ImageGL`：headless 上下文、GPU 格式转换、Anime4K 超分/修复/去模糊、水印、HDR 色调映射）已迁至独立仓库
> `imagegl-plugin`，以进程外插件方式提供；本库是纯 CPU 实现，不再链接 OpenGL。

## 2. 快速开始：读取 → 转 RGBA → 另存

```cpp
#include <cstdio>
#include "image.h"
#include "imagedefines.h"

int main()
{
    Image::Mat src = Image::ImRead("input.jpg");
    if (src.Empty())
        return 1;

    // 注意：格式参数必须是 ImgFormat 类型，不能是 int
    Image::Mat rgba(src.Cols(), src.Rows(), Format::IMAGE_FORMAT_RGBA);

    int ret = Image::ImConvertFormat(
        src.Cols(), src.Rows(), src.Format(), src.Data(),
        Format::IMAGE_FORMAT_RGBA, rgba.Data());
    if (ret != IMAGE_ERROR_OK)
    {
        std::fprintf(stderr, "convert failed: %s\n", ImageErrorToString(ret));
        return 1;
    }

    // 显式指定编码格式；IMAGE_FORMAT_NONE 表示按扩展名自动选择
    return Image::ImWrite("output.png", rgba, Format::IMAGE_FORMAT_PNG);
}
```

`ImRead()` 解码普通图片后返回的 `Mat` 格式为：

- 1 通道 → `IMAGE_FORMAT_Y8`
- 2 通道（灰度 + Alpha）→ 自动展开为 `IMAGE_FORMAT_RGBA`
- 3 通道 → `IMAGE_FORMAT_RGB24`
- 4 通道 → `IMAGE_FORMAT_RGBA`

因此灰度图（`Y8`）不能直接送进 `ImConvertFormat`（该函数当前没有灰度源分支），需要先自行扩展为 RGB24/RGBA。

## 3. 错误码

所有返回 `int` 的库函数在成功时返回 `0`（`IMAGE_ERROR_OK`），失败时返回 `ImageError` 中的负值：

| 错误码 | 值 | 含义 |
| --- | --- | --- |
| `IMAGE_ERROR_FILE_NOT_FOUND` | -101 | 文件不存在 |
| `IMAGE_ERROR_FILE_OPEN_FAILED` | -102 | 打开失败 |
| `IMAGE_ERROR_FILE_READ_FAILED` | -103 | 读失败 |
| `IMAGE_ERROR_FILE_WRITE_FAILED` | -104 | 写失败 |
| `IMAGE_ERROR_FILE_ACCESS_DENIED` | -105 | 无访问权限 |
| `IMAGE_ERROR_FORMAT_UNKNOWN` | -201 | 未知格式 |
| `IMAGE_ERROR_FORMAT_NOT_SUPPORTED` | -202 | 格式不支持 |
| `IMAGE_ERROR_OUT_OF_MEMORY` | -301 | 内存不足 |
| `IMAGE_ERROR_NULL_POINTER` | -302 | 空指针 |
| `IMAGE_ERROR_INVALID_SIZE` | -401 | 尺寸非法 |
| `IMAGE_ERROR_INVALID_FORMAT` | -402 | 格式非法 |
| `IMAGE_ERROR_EMPTY_IMAGE` | -403 | 图像为空 |
| `IMAGE_ERROR_CONVERSION_FAILED` | -501 | 转换失败 |
| `IMAGE_ERROR_UNSUPPORTED_CONVERSION` | -502 | 不支持该转换 |
| `IMAGE_ERROR_INTERNAL` | -901 | 内部错误 |

`ImageErrorToString()` 用于把错误码转成英文描述。注意部分高层 API（见各节）只用 `0/-1` 或空 `Mat` 表示失败，并不会返回上述详细错误码。

## 4. 格式体系 `Format`

### 4.1 枚举 `ImgFormat`

`Format::ImgFormat` 是库内所有像素布局的唯一来源，按族顺序排列：

```
IMAGE_FORMAT_NONE = 0
普通文件格式：PNG/JPEG/BMP/GIF/PPM/PGM/PBM/XBM/XPM/TIFF/TGA/PSD/WEBP/HEIF/AVIF/RAW/QOI/ICO/ICNS/DDS/KTX/HDR/SVG
YUV 系列：YUV444 / YUV422 / YUV420 / YUV440 / YUV411 / NV12 Tiled 变体
RGB 系列：RGB24/BGR24/RGBA/BGRA/.../RGB565/BGR565/ARGB64/AR30/...
GRAY 系列：Y16/Y8/Y800
BAYER 系列：BAYER8/10/12/16 的 RGGB/GRBG/BGGR/GBRG
其他：AI44
```

关键分界值：`IMAGE_FORMAT_NORMAL_MAX`、`IMAGE_FORMAT_YUV_MAX`、`IMAGE_FORMAT_RGB_MAX`、`IMAGE_FORMAT_GRAY_MAX`、`IMAGE_FORMAT_BAYER_MAX`。**`RGBA` 属于 RGB 系列，`IsNormalFormat(RGBA)` 为 `false`**，不要把它当文件格式处理。各格式的位宽与平面布局详见 `ImageViewLib/README.md`。

### 4.2 常用工具函数

| 函数 | 功能 |
| --- | --- |
| `unsigned CalculateImageSize(w, h, format)` | 原始像素缓冲区字节数；文件格式返回 0 |
| `unsigned GetImageBitsPerPix(format)` | 每像素位数（NV12 = 12） |
| `unsigned GetImageDepth(format)` | 每分量有效位深（8/10/12/16） |
| `unsigned GetImageStride(format, width, align)` | 行跨距 |
| `int MapStringToFormat(str)` | `"nv12"`、`"png"` → 枚举；未找到返回 `-1` |
| `std::string MapFormatToString(v)` | 枚举 → 短名 |
| `bool IsNormalFormat(v)` | 文件格式 |
| `bool IsYUVFormat(v)` / `IsRGBFormat(v)` | 对应族 |
| `bool IsGRAYFormat(v)` / `IsRAWFormat(v)` | 灰度 / Bayer |
| `bool GetTiledBlockSize(v, w, h)` | NV12 Tiled 的块尺寸 |
| `bool IsTiledFormat(v)` / `IsTiledPaddedFormat(v)` | Tiled 变体判定 |
| `unsigned NextPow2(v)` / `MortonEncode2D(...)` | Tiled 布局辅助 |
| `unsigned GetFormatCapability(v)` | `FORMAT_CAP_READ` / `FORMAT_CAP_WRITE` 位掩码 |
| `bool IsFormatReadable(v)` / `IsFormatWritable(v)` | 编解码能力 |
| `std::vector<int> QueryReadableFormats()` | 可解码格式列表 |
| `std::vector<int> QueryWritableFormats()` | 可编码格式列表 |
| `std::vector<int> QuerySupportFormats()` | 全部支持格式 |
| `std::vector<std::string> GetExtensionsFromFormat(v)` | 对应扩展名 |
| `int GetFormatIndexIn(list, v)` | 在列表中的下标，未找到为 -1 |

能力查询结果与编译期可用的第三方编解码器（libwebp/libheif/LibRaw）有关，运行时可用于填充界面下拉框。

## 5. 图像容器 `Image::Mat`

`Mat` 是一个行主序、通道交织的泛型矩阵，支持 ROI 视图与 `shared_ptr` 共享所有权。

### 5.1 构造函数

```cpp
Mat();                                              // 空矩阵
Mat(int cols, int rows, int channels, int depth = CV_8U); // 按通道数分配，format = NONE
Mat(int cols, int rows, ImgFormat format);          // 按像素格式分配
Mat(int cols, int rows, int format, void* external); // 深拷贝外部缓冲区
static Mat Adopt(ImageBuffer&& buffer);             // 接管解码缓冲区，不拷贝
Mat(int cols, int rows, int channels, const Eigen::MatrixBase<Derived>&);
Mat(const Mat& parent, int rowStart, int rowEnd, int colStart, int colEnd); // ROI 视图
```

注意参数顺序是 **`cols, rows`**，即宽在前、高在后。`Adopt` 只接受 1/3/4 通道、8 位交织缓冲区，失败时返回空 `Mat`。

不同的 `depth` 对应元素类型：

| 值 | 类型 |
| --- | --- |
| `CV_8U` | `uint8_t` |
| `CV_16S` | `int16_t` |
| `CV_32S` | `int32_t` |
| `CV_32F` | `float` |
| `CV_64F` | `double` |

### 5.2 所有权与拷贝

- `Mat` 内部数据由 `std::shared_ptr` 管理，**拷贝构造函数和 `operator=` 是浅拷贝**，多个 `Mat` 共享同一块像素。
- `Clone()` / `ImCopy()` 才是深拷贝；`CopyTo(dst)` 等价于 `dst = Clone()`。
- **用外部指针构造 `Mat(cols, rows, format, external)` 时总是深拷贝**：紧密格式拷贝整块矩阵字节，非紧密格式（NV12/I420/Y16/Bayer 等）只拷贝精确的格式字节数。构造完成后 `Mat` 拥有独立内存，调用方可以立即释放原缓冲区。
- 需要避免这次拷贝时，使用 `Mat::Adopt(ImageBuffer&&)` 接管带 `owner` 的 `ImageBuffer`；像素生命周期由 `shared_ptr` 保证（见 5.7）。
- `Data()` 在空矩阵上会触发断言，使用前先判断 `Empty()`。

### 5.3 元素访问

```cpp
T&       At<T>(int row, int col, int channel = 0);
const T& At<T>(int row, int col, int channel = 0) const;
T*       ptr<T>(int row);
unsigned char* Data();
```

`At<T>` 的 `T` 必须与 `Depth()` 一致（8 位用 `uint8_t`，浮点用 `float` 等），否则断言失败。`ptr<T>(row)` 返回该行第一个像素的第一个通道地址。

属性查询：

```cpp
int Rows() const;      int Cols() const;      int Channels() const;
int Format() const;    int Depth() const;     int Step() const;   // 行字节数
int Total() const;     size_t ElemSize() const;
bool Empty() const;    bool IsContinuous() const;
```

`GetEigenMatrix<T>()` 可直接取底层 Eigen 矩阵，但要求数据连续且 `T` 与深度匹配。

### 5.4 ROI 视图

```cpp
Image::Mat roi(parent, rowStart, rowEnd, colStart, colEnd);
```

ROI 与父对象共享数据，**不复制**。写出界会污染父图；父图被销毁后 ROI 仍然有效（`shared_ptr` 保活）。裁剪深拷贝请用 `Clone()`。

### 5.5 关键陷阱：`int` 格式值会命中通道重载

`Mat(int cols, int rows, int channels, int depth = CV_8U)` 与 `Mat(int cols, int rows, ImgFormat format)` 只差第三个参数的类型。若格式值以 `int` 变量保存，编译器会选择 **channels** 重载：

```cpp
int fmt = Format::IMAGE_FORMAT_RGBA;

// 错误：走 Mat(cols, rows, channels, depth)，channels_ = 67、format_ = NONE
Image::Mat bad(cols, rows, fmt);

// 正确：显式转成 ImgFormat，走格式重载
Image::Mat good(cols, rows, static_cast<Format::ImgFormat>(fmt));
```

直接写枚举常量（`Format::IMAGE_FORMAT_RGBA`）时类型正确，不受影响。这个错误会造成"纹理上传被拒绝、窗口空白"且没有任何报错，务必注意。

### 5.6 非紧密格式（YUV / RAW / 灰度）

`Mat(cols, rows, format)` 对 YUV 系列按 `max(格式实际大小, 4 字节/像素)` 分配容量（给 YUVA/444 留余量），对非紧密格式按精确字节数分配。此时：

- `Channels()` / `Step()` 返回格式推导值，不是分配容量；
- `At<T>` / `ptr<T>` 只对交织紧密格式有意义，**平面 YUV 不要用它们寻址**；
- 平面数据的逐像素读写请使用 `Pixel::GetPixValueByFormat` / `SetPixValueByFormat`（传入 `Data()`）；
- YUV 的 `Clone()` 要求源是连续缓冲区（不能是 ROI 子视图），否则断言并在 Release 下返回空 `Mat`；
- 文件格式（PNG/JPEG…）**不能**用于 `Mat` 的格式构造，`FormatChannels()` 会得到 0。

### 5.7 零拷贝像素缓冲区 `Image::ImageBuffer`

`ImageBuffer` 是 `ImageViewLib` 解码器的统一输出容器，也是 `Mat::Adopt` 的输入：

```cpp
namespace Image {
struct ImageBuffer
{
    uint8_t* data = nullptr;      // 首像素地址
    size_t   size = 0;            // data 中有效字节数
    size_t   stride = 0;          // 行字节数；0 表示 width * channels
    int      width = 0;
    int      height = 0;
    int      channels = 0;        // 1/3/4 为 Mat 可接管格式
    std::shared_ptr<void> owner;  // 非空时负责保活像素内存

    bool Valid() const;
    bool Owned() const;
    uint8_t* Row(int y) const;
    void Reset();

    static ImageBuffer Alloc(int w, int h, int ch,
                             size_t rowStride = 0, bool zero = false);
    static ImageBuffer Wrap(void* ptr, size_t bytes, int w, int h, int ch,
                            size_t rowStride = 0,
                            std::shared_ptr<void> owner = {});
};
}
```

- `ImageBuffer` **只能移动、不能拷贝**；移动后源对象被清空。
- `owner` 非空表示拥有（或共享）像素内存；为空则是纯借用视图，只能在调用期间使用，例如直接把栈缓冲区交给编码器。
- `stride != 0` 时允许行间有 padding；`Mat::Adopt`、`ImageWriter::Write` 和 `ImageBuffer::Row()` 都按该步长寻址。
- `ImageBuffer::Alloc` 使用 `malloc` 分配，并把 `free` 包进 `owner`；`Wrap` 不接管外部内存，除非传入自定义 `owner`。

```cpp
ImageIO::ImageReader reader;
if (reader.Load("photo.jpg"))
{
    Image::ImageBuffer buf;
    if (reader.ReadFrame(0, buf) == IMAGE_ERROR_OK)
    {
        // 不复制像素：Mat 接管 buf.owner，缓存在所有 Mat 视图销毁后释放
        Image::Mat mat = Image::Mat::Adopt(std::move(buf));
        // 使用 mat ...
    }
}
```

## 6. 高层 API（`Image` 命名空间）

### 6.1 读取、探测、写入

| API | 说明 |
| --- | --- |
| `Mat ImRead(std::string path)` | 自动识别格式并解码第一帧；失败返回空 `Mat`。解码缓冲区由 `ImageBuffer` 直接交给 `Mat::Adopt` **接管，不再整帧深拷贝**；灰度+Alpha 会展开为 RGBA |
| `Mat ImRead(std::string path, int w, int h, int format)` | 按已知尺寸/格式读取原始像素；失败返回空 `Mat`。该重载仍通过外部指针构造函数深拷贝 |
| `std::vector<Mat> ImReadAll(std::string path)` | 读取 GIF/多页 TIFF 的所有帧；单帧图返回 1 个元素。每帧同样通过 `Mat::Adopt` 接管缓冲区 |
| `int ImRead(path, w, h, format, unsigned char*& image)` | 底层原始读取。`image == nullptr` 时库内 `malloc` 并缓存，调用方不要 `free`；指针在下一次调用本重载前有效 |
| `int ImProbe(path, w, h, channels, format, size)` | 只解析文件头，不解码像素；未识别格式返回 -1 |
| `int ImWrite(path, Mat image, int format)` | 编码写文件；`format` 传 `IMAGE_FORMAT_NONE` 时按扩展名选择 |
| `int ImWrite(path, w, h, format, unsigned char* image)` | 原始像素落盘，仅接受 YUV/RGB/GRAY/BAYER，文件格式会返回 `IMAGE_ERROR_FORMAT_NOT_SUPPORTED` |

`ImRead` / `ImReadAll` 通过 `Mat::Adopt` 返回的帧已经带上格式：1 通道为 `IMAGE_FORMAT_Y8`、3 通道为 `IMAGE_FORMAT_RGB24`、4 通道为 `IMAGE_FORMAT_RGBA`。灰度+Alpha 的源数据会被展开为 RGBA。

`ImWrite(path, Mat, format)` 的行为：

- `format == IMAGE_FORMAT_NONE`：由 `ImageIO::ImageWriter` 按扩展名编码；
- 显式 PNG/JPEG/BMP/GIF/PPM/PGM/PBM/TIFF/WEBP/XBM/XPM/HEIF/AVIF：使用对应编码器；
- 显式原始格式（NV12/RGB24/…）：按 `CalculateImageSize()` 写裸数据；
- PNM（PPM/PGM/PBM）：按源 `channels` 转换。1/2 通道按灰度处理，3/4 通道按 RGB(A) 处理；Alpha 一律丢弃。灰度写 PPM 时复制到 RGB，彩色写 PGM/PBM 时用 Rec.601 亮度转灰度；
- 普通文件格式写入前，ROI 等不连续 `Mat` 会先 `Clone()` 成连续缓冲区再编码，避免按父图步长读错行；
- 普通文件格式（NONE/PNG/JPEG/…）只接受 `CV_8U` 数据，其他深度返回 `IMAGE_ERROR_INVALID_FORMAT`；
- 空 `Mat` 返回 `IMAGE_ERROR_EMPTY_IMAGE`。

普通格式编码失败时统一返回 `IMAGE_ERROR_FILE_WRITE_FAILED`；原始格式落盘失败由底层 `writeMemToFile` 返回对应错误。对可靠性敏感的场景仍建议写完后校验文件存在与大小。

### 6.2 复制、裁剪、翻转、拆分、合并

| API | 说明 |
| --- | --- |
| `Mat ImCopy(Mat)` | 深拷贝，等价 `Clone()` |
| `Mat ImClip(Mat, Rect)` | 返回 ROI **视图**（共享数据，不复制） |
| `Mat ImFlip(Mat)` | 垂直翻转，返回深拷贝；仅支持 8 位数据 |
| `int ImSplit(Mat image, Mat& out, int channelIndex)` | 抽取单通道到预分配的 `out`；仅支持 8 位 |
| `Mat ImMerge(Mat a, Mat b)` | 两图逐像素取平均；仅支持 8 位 |

`ImClip` 当前实现把 `Rect.x` 当作行起点、`Rect.y` 当作列起点（与 `x=列/y=行` 的约定相反），越界只在 Debug 下由 ROI 构造函数的 `assert` 捕获。需要精确裁剪时建议直接使用 ROI 构造函数：

```cpp
Image::Mat roi(parent, rowStart, rowEnd, colStart, colEnd);
```

`ImMerge` 会就地修改第二个参数指向的像素（两者若共享数据也会影响原图），返回值是修改前的副本；不要依赖返回值获取平均结果。

### 6.3 格式转换 `ImConvertFormat`

```cpp
int ImConvertFormat(int width, int height,
                    int srcFormat, unsigned char* src,
                    int dstFormat, unsigned char* dst);
```

- 输入输出都是**原始像素缓冲区**，`dst` 由调用方预分配，大小按 `Format::CalculateImageSize()` 计算；
- 支持 RGB↔YUV、YUV↔YUV、RGB↔RGB、RGB↔RAW、RAW↔RGB、RAW↔RAW；
- 不支持的组合返回 `IMAGE_ERROR_UNSUPPORTED_CONVERSION`，转换失败返回 `IMAGE_ERROR_CONVERSION_FAILED`；
- **不支持灰度源**（Y8/Y800/Y16）；
- 函数内部不做空指针/尺寸校验，参数非法属于调用方错误。

示例：NV12 → RGB24

```cpp
const int w = 1920, h = 1080;
std::vector<unsigned char> nv12(static_cast<size_t>(w) * h * 3 / 2);
// ... 填充 nv12 ...

Image::Mat rgb(w, h, Format::IMAGE_FORMAT_RGB24);
int ret = Image::ImConvertFormat(w, h, Format::IMAGE_FORMAT_NV12, nv12.data(),
                                 Format::IMAGE_FORMAT_RGB24, rgb.Data());
```

#### YUV 色彩矩阵（BT.601 / BT.709 / BT.2020）

YUV↔RGB 转换使用 limited range（Y 16-235，UV 16-240），支持 BT.601、BT.709、
BT.2020 三种矩阵。矩阵在进程内首次转换时解析一次，CPU 查表路径同时供本库与
imagegl 插件使用；默认 BT.601，与历史版本输出逐位一致。

解析优先级：

1. 环境变量 `IMAGE_YUV_COLOR_MATRIX`，取值 `bt601` / `bt709` / `bt2020`
   （大小写不敏感，也接受 `0` / `1` / `2`）；
2. 当前工作目录下 `imageConfig.txt` 中的 `yuvColorMatrix=bt709`；
3. 默认 `bt601`。

缺失或无法识别的值会回退到下一级，不报错。库不提供 setter，`ImageViewApp` 也不
提供设置界面；需要切换时请在启动进程前设置环境变量，或在进程工作目录放置
`imageConfig.txt`。

```ini
# imageConfig.txt（当前工作目录）
yuvColorMatrix=bt709
```

#### HDR 到 SDR 色调映射

Radiance `.hdr` 以及 10/12 位带 PQ/HLG 传输特性的 HEIF/AVIF 在读取时会自动
转为 8 位 sRGB，输出 RGB24（`.hdr`）或 RGBA（HEIF/AVIF）。转换包括
PQ/HLG EOTF、BT.2020→BT.709 色域映射、BT.2390（默认）或 Reinhard 色调映射，
并带 4×4 Bayer 抖动。SDR 输入（8 位 HEIF/AVIF）不走该路径。

解析优先级（进程内首次读取时解析一次）：

1. 环境变量 `IMAGE_HDR_TONEMAP`（`on`/`off`）、`IMAGE_HDR_TARGET_NITS`、
   `IMAGE_HDR_SOURCE_PEAK_NITS`、`IMAGE_HDR_EXPOSURE`；
2. 当前工作目录 `imageConfig.txt` 中的 `hdrtonemap`、`hdrtargetnits`、
   `hdrsourcepeaknits`、`hdrexposure`；
3. 默认 `hdrtonemap=on`、目标亮度 100 nit、源峰值自动（取画面最大亮度）、
   曝光 0 EV。

```ini
hdrtonemap=on
hdrtargetnits=100
# 留空或 auto 表示自动检测
hdrsourcepeaknits=auto
hdrexposure=0
```

`IMAGE_HDR_EXPOSURE` 单位为 stops，取值范围 [-20, 20]。Radiance 约定
`1.0 = 100 nit`；HLG 参考峰值固定 1000 nit。`IMAGE_HDR_SOURCE_PEAK_NITS`
可覆盖容器/画面推导出的峰值，用于修复元数据缺失的材料。库同样不提供 setter。

### 6.4 缩放、旋转、降噪

```cpp
int ImScale(int srcW, int srcH, unsigned char* src,
            int dstW, int dstH, int format, unsigned char* dst);

int ImRotate(int srcW, int srcH, unsigned char* src,
             int dstW, int dstH, int format, int angle,
             unsigned char* dst);

int ImDenoise(int width, int height, int format,
              unsigned char* src, unsigned char* dst, int algorithm);
```

- `ImScale`：源/目标同格式。固定使用 CPU 路径：**双三次插值 + 边缘 Clamp**，目标尺寸任意。
- `ImRotate`：`angle` 为角度，**正值为顺时针**。0/90/180/270 走快速路径；90/270 时 `dstW/dstH` 必须与源尺寸交换（`dstW == srcH && dstH == srcW`）。任意角度使用双线性采样，边界填充 0。
- `ImDenoise`：`algorithm` 取值 `0/1 = 均值`、`2 = 中值`、`3 = 高斯`，核大小固定 3×3、边界 Clamp，源/目标同尺寸同格式。未知算法返回 -1。始终使用 CPU 滤波器。
- 三者都只接受原始缓冲区，没有 `Mat` 重载；转换 `Mat` 时传 `mat.Data()` 与 `mat.Format()`。

```cpp
Image::Mat dst(640, 360, Format::IMAGE_FORMAT_RGBA);
Image::ImScale(src.Cols(), src.Rows(), src.Data(),
               640, 360, src.Format(), dst.Data());
```

这些处理函数通过 `Pixel` 层按像素工作，适合 RGB/GRAY 等行主序格式；平面 YUV 数据不建议直接使用。

### 6.5 色彩空间转换 `ImConvertColorSpace`

```cpp
int ImConvertColorSpace(Mat src, Mat dst, MatCsTransFlags flags);
```

在 sRGB（BT.709/D65）与 CIE XYZ 之间转换：

- `CV_TRANS_RGB_TO_XYZ`：`src` 为 8 位 RGB24/RGBA，`dst` 为同通道数的 `CV_32F`；
- `CV_TRANS_XYZ_TO_RGB`：`src` 为 `CV_32F` XYZ，`dst` 为 8 位；
- `CV_TRANS_UNKNOWN`：不做事，返回 0。

参数校验依赖 `assert`（Release 下不检查），且当前库内没有调用者；需要逐像素高精度转换时也可以直接使用 `RGBToXYZConverter`（`process/imagecstrans.h`）。

### 6.6 HDR ⇄ SDR 转换 `ImHdr2Sdr` / `ImSdr2Hdr`

```cpp
int ImHdr2Sdr(const ImageBuffer& src, const ImageColorInfo& color,
              ImageBuffer& dst);
int ImHdr2Sdr(const ImageBuffer& src, const ImageColorInfo& color,
              ImageBuffer& dst, const ImageHdr::ToneMapOptions& options);

int ImSdr2Hdr(const ImageBuffer& src, ImageBuffer& dst,
              ImageColorInfo* dstColor = nullptr);
int ImSdr2Hdr(const ImageBuffer& src, ImageBuffer& dst,
              ImageColorInfo* dstColor, const ImageHdr::Sdr2HdrOptions& options);
```

- `ImHdr2Sdr`：输入为 **PQ/HLG 的 16 位样本**（`src.bitDepth` 9..16，3/4 通道），
  `color.transferCode` 取 NCLX `16`（PQ）或 `18`（HLG），`color.bt2020Primaries`
  指定源色域；`color.sourcePeakNits > 0` 时作为源峰值覆盖自动测量。输出为 8 位
  RGB24/RGBA（通道数跟随源）。不含 `Hdr2SdrOptions` 的重载会先调用
  `ImageHdr::ResolveToneMapOptions()`（环境变量 / `imageConfig.txt` / 默认值）。
  Radiance `.hdr` 的线性浮点源不经过 `ImageBuffer`，仍使用 `Hdr2SdrRead`。
- `ImSdr2Hdr`：输入为 8 位 sRGB/BT.709（1/3/4 通道），CPU 实现：sRGB 反线性化 →
  按亮度做 highlight knee/gamma 提亮 → BT.709→BT.2020 矩阵 → `NitsToPq()` →
  10-bit 量化 + 8×8 抖动。输出为 **packed RGB10 PQ10**：每像素 3 个 uint16
  小端样本（值 0..1023，`dst.bitDepth == 10`），可直接传给
  `HeifWriteHdrAvif()`。`dstColor` 非空时写入 PQ/BT.2020 的 NCLX 元数据。
- 两个函数在 `dst` 为空时自动分配对应布局；若传入非空 `dst`，尺寸/通道/位深必须
  匹配，否则返回 `IMAGE_ERROR_INVALID_SIZE`。

`Sdr2HdrOptions`（`io/imagehdr.h`）字段与默认值：

```cpp
struct Sdr2HdrOptions
{
    int   structSize;        // 0 或 sizeof(Sdr2HdrOptions)
    int   enabled;           // 1 转换，0 拒绝
    float sdrWhiteNits;      // 100
    float diffuseWhiteNits;  // 203
    float peakNits;          // 1000
    float highlightKnee;     // 0.9，取值 (0,1)
    float highlightGamma;    // 2.0，必须 > 0
};
```

`MakeDefaultSdr2HdrOptions()` / `ValidateSdr2HdrOptions()` 提供默认值与校验；
`ConvertSdr2Hdr()` 为对应的底层原始缓冲区接口。

### 6.7 CPU 文字水印 `ImWatermark`

```cpp
int ImWatermark(const ImageBuffer& src, ImageBuffer& dst,
                const ImageProcess::WatermarkOptions& options);
int ImWatermark(ImageBuffer& image,
                const ImageProcess::WatermarkOptions& options);
```

- 仅支持 **tight / 非 tight 均可的 8-bit RGB24/RGBA** 输入；`ImWatermark` 会在需要时
  通过临时 tight 缓冲处理 stride、自动分配 `dst`，并支持原地重载。
- `dst` 非空时尺寸与通道数必须与源一致，否则返回 `IMAGE_ERROR_INVALID_SIZE`。
- 文字仅支持可打印 ASCII `0x20..0x7E`，小写按大写渲染；`text` 为空、包含非法字符、
  `opacity` 不在 `(0,1]` 或旋转/平铺参数非法时返回 `IMAGE_ERROR_INVALID_SIZE`。
- `height > 0` 时按图像高度比例决定文字高度；`height == 0` 时使用
  `fontPixelHeight`。实际高度会被限制在 `8..4096`。CPU 路径固定使用内置点阵字体，
  `fontPixelHeight` 只在 App 的插件模式中作为可选字号。
- RGB24 直接混合三通道；RGBA 只混合 RGB，alpha 从源图原样复制。
- 旋转正值为顺时针；`tile == true` 时按 `tileSpacing` 平铺。
- 底层 `ImageProcess::WatermarkImage` 要求 `src` / `dst` 均为 tight 缓冲，
  `src` 与 `dst` 格式一致；失败返回 `-1`。

```cpp
Image::ImageBuffer dst;
ImageProcess::WatermarkOptions options;
options.text = "CONFIDENTIAL";
options.height = 0.12f;
options.opacity = 0.4f;
options.rotationDegrees = -30.0f;
if (Image::ImWatermark(src, dst, options) != IMAGE_ERROR_OK)
{
    // 处理错误
}
```

## 7. 逐像素访问 `Pixel`

```cpp
struct PixValue { unsigned char x, y, z, a; };  // 4 通道值
struct PixPos   { unsigned int x, y; };         // x=列，y=行

int GetPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height,
                        PixValue& value, PixPos& pos, int format);

int SetPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height,
                        PixValue& value, PixPos& pos, int format);
```

`PixValue` 各分量的语义由格式决定（RGB24：`x=R, y=G, z=B`；单通道格式只用 `x`）。返回 0 表示成功，非 0 表示格式不支持或坐标越界。该接口屏蔽了 RGB 打包、YUV 平面、Bayer 等布局差异，是处理非紧密格式的推荐方式。

```cpp
Pixel::PixValue v;
Pixel::PixPos p{100, 50};
if (Pixel::GetPixValueByFormat(yuvMat.Data(), yuvMat.Cols(), yuvMat.Rows(),
                               v, p, yuvMat.Format()) == 0)
{
    // 使用 v
}
```

## 8. 底层处理 `ImageProcess`

`ImageProcess` 是 `ImScale`/`ImRotate`/`ImDenoise` 的实现层，也可直接调用以自定义参数：

```cpp
struct ImageBufferView { unsigned char* data; int width; int height; int format; };

enum class Interpolation   { Nearest, Bilinear, Bicubic };
enum class BorderMode      { Clamp, Constant };
enum class DenoiseAlgorithm{ Average, Gaussian, Median };

struct ScaleOptions   { Interpolation interpolation = Interpolation::Bilinear;
                        BorderMode borderMode = BorderMode::Clamp; };
struct RotateOptions  { float angleDegrees = 0.0f;
                        Interpolation interpolation = Interpolation::Bilinear;
                        BorderMode borderMode = BorderMode::Clamp;
                        unsigned char fillValue = 0; };
struct DenoiseOptions { DenoiseAlgorithm algorithm = DenoiseAlgorithm::Average;
                        int kernelSize = 3;
                        BorderMode borderMode = BorderMode::Clamp; };
struct WatermarkOptions { /* 字段与默认值见 §6.7 */ };

int ScaleImage    (const ImageBufferView& src, ImageBufferView& dst, const ScaleOptions&);
int RotateImage   (const ImageBufferView& src, ImageBufferView& dst, const RotateOptions&);
int DenoiseImage  (const ImageBufferView& src, ImageBufferView& dst, const DenoiseOptions&);
int WatermarkImage(const ImageBufferView& src, ImageBufferView& dst, const WatermarkOptions&);
```

约束：`src`/`dst` 非空、格式一致；缩放可改变尺寸，旋转/降噪/水印要求尺寸一致（旋转 90/270 需交换宽高）；降噪核大小会被强制为不小于 3 的奇数。水印只接受 8-bit RGB24/RGBA 且要求 tight 缓冲；失败返回 -1。

`imagecommon.h` 另外提供 `ValidateImage`、`ValidateSameFormat`、`ReadPixel`/`WritePixel`、`SampleNearest/Bilinear/Bicubic` 等辅助函数。

## 9. 工具 `ImageUtils`

### 9.1 图像指标

```cpp
int CalcImageHistogram(const unsigned char* data, int w, int h,
                       int channels, ImageHistogram* out);

double CalcPSNR(const unsigned char* a, const unsigned char* b,
                size_t byteCount, double* outMse = nullptr);
```

- 直方图为每通道 256 桶；`data` 必须是紧密交织的 8 位数据，`channels` 1..4；`out` 内部会先清空。
- `CalcPSNR` 按字节统计 MSE、峰值固定 255；两图完全相同时返回 `+inf`，参数非法返回 `-1.0`（同时写入 `outMse`）。

### 9.2 文件与哈希

| 函数 | 说明 |
| --- | --- |
| `unsigned long GetCurrentTime()` | 当前时间（毫秒） |
| `std::string GetFileExtension(path)` | 小写扩展名（不含点） |
| `long long GetFileSize(path)` | 文件字节数，失败 -1 |
| `std::string GetFileName(path)` | 路径中的文件名 |
| `std::string GetFileMD5(path)` | 文件 MD5（小写十六进制） |
| `std::string GetImageMD5(data, len)` | 内存缓冲区 MD5 |

## 10. 编解码 `ImageIO`

`ImRead`/`ImWrite` 的底层实现，需要多帧控制或复用 reader 时可直接使用：

```cpp
ImageIO::ImageReader reader;
if (reader.Load("anim.gif"))
{
    int frames = reader.GetFrameCount();
    for (int i = 0; i < frames; ++i)
    {
        Image::ImageBuffer buf;                 // 零拷贝：owner 持有本帧内存
        if (reader.ReadFrame(i, buf) != IMAGE_ERROR_OK)
            continue;
        int w = reader.getWidth();
        int h = reader.getHeight();
        int c = reader.getChannels();
        int delay = reader.GetFrameDelay(i);

        // 需要长期持有时交给 Mat；否则 buf 在循环结束时即可释放
        Image::Mat frame = Image::Mat::Adopt(std::move(buf));
    }
}

ImageIO::ImageWriter writer("png");
Image::ImageBuffer out = Image::ImageBuffer::Wrap(
    pixels, pixelBytes, width, height, 4);
bool ok = writer.Write("out.png", out);
```

- `ImageReader::Load()` 只解析文件头；`ReadFrame()` 解码。
- 推荐使用 `ReadFrame(int, Image::ImageBuffer&)`：返回的 `ImageBuffer` 自带 `owner`，可与 `Mat::Adopt` 共享所有权，不复制像素。
- `ReadFrame(int, unsigned char*&)` 为兼容重载，返回借用指针，仅在该 reader 下一次 `ReadFrame()` 前有效；`ReadFrame(unsigned char*&)` 等价于第 0 帧。
- `ImageWriter::Write(filename, const ImageBuffer&)` 会按 `stride` 读取；非紧密缓冲区会先逐行复制到临时紧密缓冲区再编码。
- 支持格式随编译选项（stb / TinyTIFF / giflib / libwebp / libheif / LibRaw）变化。
- `ImageWriter` 按构造参数或扩展名选择编码器，输入必须是 8 位、1/3/4 通道的行主序数据。

### 10.1 10/12-bit HEIF/AVIF（高比特深度）

8-bit 的 `ReadFrame()` / `Write()` 语义不变。高比特深度数据由 `ImageBuffer`
承载：`bitDepth` 为 8 时每样本 1 字节，10/12/16 时每样本 2 字节（交错
`uint16_t`，右对齐到 `bitDepth`，行可能带 padding，用 `stride`/`Row16()`
寻址）。颜色元数据单独放在 `ImageColorInfo` 里。

```cpp
ImageIO::ImageReader reader;
reader.Load("photo.avif");
if (reader.IsHighBitDepth())                    // 依据头部探测，8-bit 格式为 false
{
    Image::ImageBuffer img;
    Image::ImageColorInfo color;
    if (reader.ReadFrame16(0, img, &color, 4) == IMAGE_ERROR_OK)
    {
        // img.bitDepth: 10 或 12；img.Data16()/Row16() 为样本指针
        // color: transferCode / colorPrimaries / matrixCoefficients /
        //        fullRange / sourcePeakNits 等 NCLX/HDR 元数据
    }
}

// 由 ImageBuffer 直接写回（bitDepth > 8 时 Write 自动转 Write16）
ImageIO::ImageWriter writer("avif");
bool ok = writer.Write("out.avif", img /* 10/12-bit */);
```

- `ReadFrame16()` 仅支持 HEIF/AVIF 主图（`index == 0`）且源必须 >8-bit；其他格式、8-bit 源或 `index != 0` 返回 `IMAGE_ERROR_FORMAT_NOT_SUPPORTED`。
- `Write16()` 仅支持 `.avif`（AV1）；`SupportsHighBitDepthWrite()` 与 `HeifWrite16Supported()` 等价，无编码器时返回 false。
- `Write(filename, const ImageBuffer&, color, nullptr)` 会用 buffer 自身的 `bitDepth`/`channels` 与 `ImageColorInfo` 推导编码参数；带 padding 的行会自动重排为紧致行。
- 仍然保留 `Write16(filename, width, height, const uint16_t* samples, options)` 用于已有紧致样本数组。
- 读取 10/12-bit 源时，`ImRead()` / `ReadFrame()` 仍返回 8-bit 显示数据（HDR 会 tone map）；保持精度请使用 `ReadFrame16()`。

## 11. HDR、元数据与 SVG

HDR 显示与色调映射、EXIF 元数据解析、SVG 栅格化都是 CPU 实现。GPU 能力已迁出本库，见 11.4。

### 11.1 Radiance HDR 与 CPU 色调映射

`io/imagehdr.h`（`namespace ImageHdr`）同时提供“解码为高精度样本”和“色调映射为 8 位显示数据”两条路径：

| 接口 | 作用 |
| --- | --- |
| `ReadHdr2SdrSource(filename, Hdr2SdrSource&)` | 解码 Radiance `.hdr` 或 10/12-bit PQ/HLG 源，输出 `samples16`（整数）或 `samplesFloat`（线性浮点），并填充宽高、通道、位深、stride、传递函数与色域 |
| `Hdr2SdrRead(filename, ImageBuffer&)` | 解码 + 色调映射，直接得到 8 位显示缓冲（`ImRead()` 内部走这条路径） |
| `ToneMapHdr2Sdr(...)` | 16 位 PQ/HLG 样本 → 8 位 SDR |
| `ToneMapRadiance2Sdr(...)` | 线性浮点样本 → 8 位 SDR，按 `ToneMapOptions` 配置 |
| `Bt2020ToBt709(...)` | BT.2020 → BT.709 色域转换辅助 |
| `MakeDefaultToneMapOptions()` / `ValidateToneMapOptions()` / `ResolveToneMapOptions()` | 默认值、校验与“运行参数 → 配置”合并 |
| `PqToNits()` / `NitsToPq()` | PQ 码值与绝对亮度互转 |

`ToneMapOptions` 字段：

```cpp
struct ToneMapOptions
{
    int   structSize;      // 0 或 sizeof(ToneMapOptions)，用于 ABI 兼容
    int   enabled;         // 0 关闭（仅传递，不压缩高光）
    int   operatorType;    // ToneMapOperator：BT.2390 / Reinhard / None
    float targetNits;      // SDR 输出漫反射白，默认 100
    float sourcePeakNits;  // 0 = 自动测量，1..10000 指定源峰值
    float exposure;        // 曝光补偿（stop）
};
```

`ResolveToneMapOptions()` 会读取环境变量与程序目录的 `imageConfig.txt`：
`hdrtargetnits`、`hdrexposure`、`hdrsourcepeaknits`、`hdrtonemap=off`。默认
BT.2390、100 nits、自动峰值、0 EV。

CPU 侧同时提供 SDR→HDR（HDR10 PQ10）方向：`Sdr2HdrOptions` +
`ConvertSdr2Hdr()` 将 8 位 sRGB/BT.709 转为 packed RGB10（3×uint16 LE，
0..1023），`Image::ImSdr2Hdr` 为其 `ImageBuffer` 高层封装，字段与用法见
[§6.6](#66-hdr--sdr-转换-imhdr2sdr--imsdr2hdr)。该路径不依赖 GPU 插件，
输出可直接交给 `HeifWriteHdrAvif()`。

### 11.2 EXIF / GPS 元数据

`Image::ImReadMetaData(path, format, out)` 只扫描文件头与元数据容器，不调用像素解码：

```cpp
Image::ImageMetadata meta;
int ret = Image::ImReadMetaData("photo.jpg", Format::IMAGE_FORMAT_JPEG, meta);
if (ret == IMAGE_ERROR_OK && meta.hasExif)
{
    // meta.make / model / lens / dateTimeOriginal / exposureTime
    // meta.fNumber / isoSpeed / focalLength / focalLength35 / orientation
    // meta.colorSpace / comment
    if (meta.gps.valid)
    {
        // meta.gps.latitude / longitude / altitude
    }
}
```

- 支持的格式：JPEG、PNG、TIFF（EXIF 容器扫描），WebP、GIF，HEIF/AVIF（libheif），以及 Camera RAW（LibRaw）。
- 返回值：解析到任意元数据返回 `IMAGE_ERROR_OK`；格式不支持返回 `IMAGE_ERROR_FORMAT_NOT_SUPPORTED`；无元数据时 `hasExif == false`。
- `ImageMetadata` 只包含 EXIF/容器元数据；文件名、路径、文件大小、宽高等基本信息由 UI 从加载上下文获取，不在此结构内。
- 打开图像时在加载线程调用，不阻塞 UI；结果缓存在应用侧。

### 11.3 SVG 栅格化

`io/imagesvg.h`（`namespace ImageSvg`）：

```cpp
bool SvgRead(const char* filename, Image::ImageBuffer& out);
```

- 使用内置 nanosvg 解析，按 SVG 的固有尺寸渲染为 RGBA（`bitDepth = 8`）。
- 只读，没有对应的 SVG 写入器；`ImRead()` 在探测到 `IMAGE_FORMAT_SVG` 时调用它。

### 11.4 GPU 能力：imagegl-plugin

`ImageGL`（无窗口上下文、GPU 格式转换、Anime4K 超分/修复/去模糊、双边降噪与后处理、文字水印、SDR↔HDR 色调映射）已整体迁移到独立仓库
`imagegl-plugin`，以进程外插件方式运行，通过 C ABI 与自定义线协议通信。ImageViewer 只负责：

- 发现插件（`<exe>/plugins/imagegl/` → `<exe>/plugins/` → `<exe>/`）；
- 启动沙箱宿主 `ivplugin-host`，必要时用共享内存 arena 传递像素；
- 在菜单与作业层按算子能力（`IVP_OP_*`）启停功能。

插件协议、线程模型与性能数据见 [插件方案设计](imageviewer-plugin-design.md)。

## 12. 日志

```cpp
enum LogLevel      { LOG_LEVEL_NONE ... LOG_LEVEL_VERBOSE };
enum LogOutputMode { LOG_OUTPUT_NONE, LOG_OUTPUT_FILE,
                     LOG_OUTPUT_CONSOLE, LOG_OUTPUT_BOTH };

void SetLogLevel(LogLevel);
void SetLogOutputMode(LogOutputMode);
LogOutputMode GetLogOutputMode();
void SetLogFile(const char* path);          // 默认 app_debug.log
void SetLogCallback(void (*cb)(const char*));
```

日志宏：`LOGV/LOGI/LOGD/LOGW/LOGE/LOGC/LOGP`，以及 `LOG_CHECK_COND_RETURN` 等检查宏。默认级别与输出模式由库初始化设置；`ImageViewApp` 在 `Initialize()` 中把输出模式设为 `LOG_OUTPUT_NONE`，需要通过界面开启"Log to File"才会写文件。

## 13. 性能统计

计时统计接口位于 `namespace ImageUtils`（`utils/perfstat.h`）。

```cpp
namespace ImageUtils {

void PerfSetEnabled(int on);        // 默认关闭，零开销
void PerfRecord(const char* name, double ms);
const PerfStat* PerfQuery(const char* name);
int  PerfGetStats(PerfStatItem* items, int max);
void PerfReset();                   // 同时清空统计与事件
void PerfReport();                  // 通过 LOGI 打印

// 逐条事件（ScopedTimer / PerfRecord 的每次样本）
struct PerfEvent {
    uint64_t index;      // 从 1 开始递增
    char name[64];
    long long startUs;   // 墙钟微秒（Unix epoch）
    long long endUs;
};
int  PerfGetEvents(PerfEvent* out, int max); // 取最近 max 条，时间升序
int  PerfEventCount();
void PerfClearEvents();             // 清空事件并将序号重置为 1

class ScopedTimer { explicit ScopedTimer(const char* name); };  // 作用域计时

int  PerfTraceStart(const char* path);  // Chrome Trace JSON，可用 ui.perfetto.dev 打开
void PerfTraceStop();
void PerfTraceX(const char* name, double ms);
void PerfTraceBegin(const char* name);
void PerfTraceEnd();
int  PerfInitFromEnv();             // PERF_STAT=1、PERF_TRACE=<path>

} // namespace ImageUtils
```

`PerfGetEvents`/`PerfEventCount`/`PerfClearEvents` 的事件缓冲最多保留最近 4096 条。
只要 `PerfIsEnabled()` 或 `PerfTraceIsActive()` 任一为真，`ScopedTimer` 与
`PerfRecord` 就会追加事件；`PerfTraceBegin/End/X` 仅写入 trace 文件，不进入事件列表。

## 14. 使用注意事项

1. **格式参数类型**：向 `Mat` 构造传格式时必须是 `Format::ImgFormat`，`int` 会命中通道重载（见 5.5）。
2. **参数顺序**：`Mat(cols, rows, ...)` 是宽、高；`Rect` 中 `x` 为列、`y` 为行。
3. **深拷贝语义**：`Mat` 赋值/传参是浅拷贝，需要独立数据时显式 `Clone()`；ROI 与父图共享内存。
4. **空图检查**：`ImRead`/`ImReadAll` 失败返回空，`Data()`/`At()` 在空图上会断言。
5. **缓冲区大小**：`ImConvertFormat`/`ImScale`/`ImRotate`/`ImDenoise` 不校验缓冲区，调用方必须按 `CalculateImageSize()` 预分配。
6. **灰度**：`ImConvertFormat` 不支持灰度源；`ImRead` 的灰度结果需要先扩展。
7. **平面 YUV**：不要用 `At`/`ptr`，改用 `Pixel` 接口；YUV 的 `Clone()` 要求连续缓冲区。
8. **零拷贝生命周期**：`Mat::Adopt` 会接管 `ImageBuffer::owner`；不要手动释放已交给 `Adopt` 的内存，也不要在借用型 `ImageBuffer`（`owner == nullptr`）失效后继续使用对应 `Mat`。
9. **CPU 边界**：`ImConvertFormat`/`ImScale`/`ImDenoise`/`ImRotate` 均为纯 CPU 实现，不会自动走 GPU；需要 GPU 算子请通过 imagegl 插件。
10. **线程**：`ImRead` 的裸指针重载使用函数内静态缓冲区，不适合多线程并发调用；`ImReadMetaData` 不共享解码器状态，可并发调用。
