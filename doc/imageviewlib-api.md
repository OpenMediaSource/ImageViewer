# ImageViewLib 公开 API 使用说明

本文说明 `ImageViewLib` 对外提供的 C++ 接口：图像容器、格式体系、文件读写、格式转换、缩放/旋转/降噪、逐像素访问、GPU 加速、日志与性能统计。示例代码默认包含：

```cpp
#include "image.h"          // Image::Mat 与 Im* 高层 API
#include "imagebuffer.h"    // Image::ImageBuffer（零拷贝像素缓冲区）
#include "imageformat.h"    // Format::ImgFormat 与格式工具
#include "imagedefines.h"   // ImageError 错误码
```

构建目标为静态库 `ImageView`（同时链接 `ImageGL`），C++ 标准为 C++17。本库没有跨模块的导出宏，属于源码级 API，按上面的头文件直接包含即可。

## 1. 模块与头文件

| 头文件 | 命名空间 | 主要内容 |
| --- | --- | --- |
| `common/imagedefines.h` | 全局 | `ImageError` 错误码、`ImageErrorToString()` |
| `common/imagebuffer.h` | `Image` | `ImageBuffer` 零拷贝 8 位交织像素缓冲区 |
| `image/image.h` | `Image` | `Mat`、`Rect`、`MatDepth`、`MatCsTransFlags`、`Im*` 高层 API |
| `image/imageformat.h` | `Format` | `ImgFormat` 枚举、格式分类/尺寸/能力查询 |
| `image/imagepixel.h` | `Pixel` | `PixValue`/`PixPos`、逐像素读写 |
| `image/imagecal.h` | `ImageCal` | 1D/2D FFT、IFFT |
| `process/imageprocess.h` | `ImageProcess` | 缩放、旋转、降噪及选项结构 |
| `process/imagecommon.h` | `ImageProcess` | 缓冲区校验、采样、像素读写辅助 |
| `process/imagefmttrans.h` | 全局 | RGB/YUV/RAW/BAYER 互转 |
| `process/imagecstrans.h` | 全局 | `RGBToXYZConverter`（sRGB↔XYZ） |
| `utils/imageeval.h` | `ImageUtils` | 直方图、PSNR |
| `utils/imageutils.h` | `ImageUtils` | 路径/文件大小/MD5/时间 |
| `utils/log.h` | 全局 | 日志级别、输出模式、`LOGI` 等宏 |
| `utils/perfstat.h` | `ImageUtils` | 计时统计、Perfetto/Chrome trace |
| `io/imageio.h` | `ImageIO` | 底层 `ImageReader` / `ImageWriter`，支持 `ImageBuffer` 零拷贝读写 |
| `opengl/glheadless.h` | `ImageGL` | 无窗口 OpenGL 上下文 |
| `opengl/glformattrans.h` | `ImageGL` | `GlFormatConvert()`（通用 src→dst）、`GlFormatConvertOutputSize()`、`GlFormatConvertSupported()` |
| `opengl/glscale.h`、`gldenoise.h`、`glrestore.h`、`gldeblur.h`、`glpostprocess.h` | `ImageGL` | GPU 缩放、降噪、修复（Anime4K Restore）、锐化/去模糊（Anime4K Deblur）、视频后处理 |
| `opengl/glwatermark.h` | `ImageGL` | 可配置 ASCII 文字水印（位置/颜色/透明度/旋转/平铺） |
| `opengl/glhdr2sdr.h` | `ImageGL` | `GlToneMapHdr2Sdr()` / `GlToneMapRadiance2Sdr()`：GPU HDR→SDR 离屏色调映射 |
| `opengl/glsdr2hdr.h` | `ImageGL` | `GlSdr2HdrConvert()`：GPU SDR→HDR10（PQ10）转换 |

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
- 像素数大于 1920×1080 且 `GlFormatConvertSupported(srcFormat, dstFormat)` 为真时，
  会先尝试 GPU 路径（`GlFormatConvert`），失败自动回退 CPU；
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
BT.2020 三种矩阵。矩阵在进程内首次转换时解析一次，CPU 查表与 GPU uniform 同时
生效；默认 BT.601，与历史版本输出逐位一致。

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

- `ImScale`：源/目标同格式。`RGBA` 先尝试 `GlScale`（未配置或失败时自动回退），CPU 路径固定为**双三次插值 + 边缘 Clamp**。目标尺寸任意。
- `ImRotate`：`angle` 为角度，**正值为顺时针**。0/90/180/270 走快速路径；90/270 时 `dstW/dstH` 必须与源尺寸交换（`dstW == srcH && dstH == srcW`）。任意角度使用双线性采样，边界填充 0。
- `ImDenoise`：`algorithm` 取值 `0/1 = 均值`、`2 = 中值`、`3 = 高斯`，核大小固定 3×3、边界 Clamp，源/目标同尺寸同格式。未知算法返回 -1。
  与 `ImScale` 相同的 GPU 优先模式：`RGBA` 且像素数 **大于 1080p（1920×1080）** 时自动走 `GlDenoise` GPU 路径（均值→`BILATERAL_MEAN`、中值→`BILATERAL_MEDIAN`），失败自动回退 CPU；高斯无 GPU 等价，恒走 CPU。GPU 为 Anime4K 双边降噪，结果与 CPU 滤波器略有差异。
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

int ScaleImage  (const ImageBufferView& src, ImageBufferView& dst, const ScaleOptions&);
int RotateImage (const ImageBufferView& src, ImageBufferView& dst, const RotateOptions&);
int DenoiseImage(const ImageBufferView& src, ImageBufferView& dst, const DenoiseOptions&);
```

约束：`src`/`dst` 非空、格式一致；缩放可改变尺寸，旋转/降噪要求尺寸一致（旋转 90/270 需交换宽高）；降噪核大小会被强制为不小于 3 的奇数。失败返回 -1。

`imagecommon.h` 另外提供 `ValidateImage`、`ValidateSameFormat`、`ReadPixel`/`WritePixel`、`SampleNearest/Bilinear/Bicubic` 等辅助函数。

## 9. 频域计算 `ImageCal`

```cpp
struct Complex { double re, im; };

void FFT  (Complex* timeDomain, Complex* freqDomain, int power);  // 长度 = 1 << power
void IFFT (Complex* freqDomain, Complex* timeDomain, int power);
void FFT2 (Complex* timeDomain, long width, long height, Complex* freqDomain);
void IFFT2(Complex* freqDomain, long width, long height, Complex* timeDomain);
```

采用基 2 Cooley–Tukey，**宽高必须是 2 的幂**（不满足会越界），输入输出数组由调用方预分配；`ComplexAdd/Sub/Mul/Div` 为复数辅助运算。

## 10. 工具 `ImageUtils`

### 10.1 图像指标

```cpp
int CalcImageHistogram(const unsigned char* data, int w, int h,
                       int channels, ImageHistogram* out);

double CalcPSNR(const unsigned char* a, const unsigned char* b,
                size_t byteCount, double* outMse = nullptr);
```

- 直方图为每通道 256 桶；`data` 必须是紧密交织的 8 位数据，`channels` 1..4；`out` 内部会先清空。
- `CalcPSNR` 按字节统计 MSE、峰值固定 255；两图完全相同时返回 `+inf`，参数非法返回 `-1.0`（同时写入 `outMse`）。

### 10.2 文件与哈希

| 函数 | 说明 |
| --- | --- |
| `unsigned long GetCurrentTime()` | 当前时间（毫秒） |
| `std::string GetFileExtension(path)` | 小写扩展名（不含点） |
| `long long GetFileSize(path)` | 文件字节数，失败 -1 |
| `std::string GetFileName(path)` | 路径中的文件名 |
| `std::string GetFileMD5(path)` | 文件 MD5（小写十六进制） |
| `std::string GetImageMD5(data, len)` | 内存缓冲区 MD5 |

## 11. 编解码 `ImageIO`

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

### 11.1 10/12-bit HEIF/AVIF（高比特深度）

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

## 12. GPU / OpenGL 模块

GPU 功能通过**无窗口上下文**实现，调用方不需要创建窗口，函数内部会自动获取/恢复上下文。本模块所有公开接口位于 `namespace ImageGL`。

### 12.1 无窗口上下文

```cpp
namespace ImageGL {

int  GlInitHeadless();                 // 初始化，成功返回 0
void GlShutdownHeadless();
bool GlHasHeadlessContext();
bool GlMakeHeadlessCurrent();          // 手动获取（可嵌套、进程内串行）
void GlMakeHeadlessNotCurrent();
bool GlIsHeadlessCurrent();
bool GlHeadlessSupportsGL33();
class GlHeadlessScope { bool IsValid() const; };  // RAII 版本

} // namespace ImageGL
```

只有在需要自行提交 GL 命令时才需要手动获取上下文；`GlFormatConvert`/`GlScale`/`GlDenoise`/`GlRestore`/`GlVideoPostProcess` 会自动处理。

> **重要**：`GlInitHeadless()` 必须在**长生命周期线程**（通常是主线程）上调用。
> 其背后的隐藏 GLFW 窗口绑定创建线程的消息队列——如果在短命 worker 线程中首次
> 惰性初始化，该线程退出后隐藏窗口的属主线程随之消亡，之后任何线程的
> `wglMakeCurrent` 都会失败（WGL 错误 200"不支持请求的转换操作"）。
> `ImageViewApp` 在 `Application::Initialize()`（主线程）中提前调用 `GlInitHeadless()`。

### 12.2 格式转换

```cpp
int    GlFormatConvert(const unsigned char* src, int srcFormat,
                       int width, int height,
                       unsigned char* dst, int dstFormat);
size_t GlFormatConvertOutputSize(int width, int height, int dstFormat);
bool   GlFormatConvertSupported(int srcFormat, int dstFormat);
const char* GlFormatLastError();
```

接口为通用的 **源格式 → 目标格式** 形态。当前实现支持**任意受支持源格式 → RGBA8 / RGB24**
（复用同一套 `conv/*_to_rgba` 着色器，区别只在渲染目标与读回格式）；其他目标格式
（如 NV12 / P010 / YUYV）尚未实现，返回 -1 并在 `GlFormatLastError()` 中说明。
后续新增编码格式只需扩展实现，接口签名不变。

- `GlFormatConvertOutputSize()`：RGBA8 = `width * height * 4`；
  RGB24 = `width * height * 3`（行紧密排列，丢弃 alpha）；不支持的 `dstFormat` 返回 0；
- `GlFormatConvertSupported()`：当前构建是否支持该组合（供调用方预判/门控）；
- 成功返回 0，失败返回 -1，原因见 `GlFormatLastError()`。

`Image::ImConvertFormat()` 在图像大于 1080p 且 `GlFormatConvertSupported(src, dst)`
为真时会自动优先尝试 GPU 路径，失败回退 CPU。

GPU 路径与 CPU 路径共用同一色彩矩阵设置（`IMAGE_YUV_COLOR_MATRIX` 或
`imageConfig.txt`，默认 BT.601），由 conv 着色器的 uniform 注入，见 6.3 节。

### 12.3 GPU 缩放 / 降噪 / 修复 / 后处理

三者都使用相同的配置模式：`struct_size` 填 `sizeof(...)`（或 0）、`backend` 选择 `GL_GPU_BACKEND_AUTO/ANIME4K/CPU`，字符串在配置时被复制。

```cpp
typedef struct GlScaleConfig {
    int struct_size;
    int enabled;
    const char* preset;        // "off"/"hq-a"/"hq-b"/"hq-c"/"hq-d"/"fast-a"/"fast-b"/"fast-c"/"fast-d"
    const char* chain;         // 非空时覆盖 preset，逗号/空格分隔的 shader 名
    GlGpuBackend backend;
    int allow_approximate;     // 允许非精确 2x/4x，CPU 重采样到目标尺寸
    int max_texture_mb;
    int debug_log;
} GlScaleConfig;

int  GlScaleConfigure(const GlScaleConfig*);
int  GlScaleGetConfig(GlScaleConfig*);
void GlScaleResetConfig();
bool GlScaleIsAvailable();
const char* GlScaleLastError();
int  GlScale(const unsigned char* src, int srcW, int srcH,
             unsigned char* dst, int dstW, int dstH);
```

`GlDenoise` 使用 `GlDenoiseConfig`（`mode`：`GL_DENOISE_BILATERAL_MEDIAN/MEAN/MODE`）与 `GlDenoise()`；`GlRestore` 使用 `GlRestoreConfig` 与 `GlRestore()`；`GlVideoPostProcess` 使用 `GlVideoPostConfig`（`denoise` + `sharpen` + `process` 组合）与 `GlVideoPostProcess()`。输入输出均为 RGBA8，尺寸不变。

`GlRestore`（`opengl/glrestore.h`）在源分辨率上运行 Anime4K Restore 系列 shader（去压缩伪影/去模糊），不改变图像尺寸：

```cpp
typedef enum GlRestoreMode {
    GL_RESTORE_OFF = 0,
    GL_RESTORE_CNN_M = 1,          // 快，fast-a 预设的修复档
    GL_RESTORE_CNN_L = 2,
    GL_RESTORE_CNN_VL = 3,         // 质量，hq-a 预设的修复档
    GL_RESTORE_CNN_SOFT_M = 4,     // 柔和系列
    GL_RESTORE_CNN_SOFT_VL = 5,
    GL_RESTORE_GAN_UL = 6
} GlRestoreMode;

int  GlRestoreConfigure(const GlRestoreConfig*);   // 结构同 GlDenoiseConfig
int  GlRestoreGetConfig(GlRestoreConfig*);
void GlRestoreResetConfig();
bool GlRestoreIsAvailable();
const char* GlRestoreLastError();
int  GlRestore(const unsigned char* src, int width, int height,
               unsigned char* dst);
```

`mode` 默认执行 `Anime4K_Clamp_Highlights` + 对应 `Anime4K_Restore_*.glsl` 链（上游预设的防振铃做法）；`chain` 字段非空时覆盖整条链，链中所有 pass 必须保持尺寸不变。需要 OpenGL 3.3；无 CPU 回退，不可用时返回 -1 并由 `GlRestoreLastError()` 给出原因。

`GlDeblur`（`opengl/gldeblur.h`）在源分辨率上运行 Anime4K Deblur 系列 shader（基于亮度梯度的锐化/去模糊），结构同 `GlDenoise`/`GlRestore`：`mode` 取 `GL_DEBLUR_ORIGINAL`（Sobel 梯度 + 多项式细化）或 `GL_DEBLUR_DOG`（高斯差分），`chain` 可覆盖；输入输出 RGBA8、尺寸不变，需 OpenGL 3.3，无 CPU 回退。`GlVideoPostProcess` 的 `sharpen = GL_SHARPEN_DEBLUR_DOG` 亦复用同一 shader。

### 12.4 GPU 文字水印

`GlWatermark*`（`opengl/glwatermark.h`）在 RGBA8 图像上叠加可配置的 ASCII 文字水印，输入输出尺寸不变。它与 `GlVideoPostProcess` 独立，不占用 `GlVideoPostConfig::process`。

```cpp
typedef struct GlWatermarkConfig {
    int struct_size;
    int enabled;
    const char* text;          // 单行 ASCII，Configure 内部复制
    int font_pixel_height;     // 0 = 默认 64；否则 8..512
    float color[3];            // RGB 0..1
    float opacity;             // 0..1，必须大于 0
    float center_x;            // 左上角原点，0..1
    float center_y;
    float height;              // 占图像高度比例，0..1，必须大于 0
    float rotation_degrees;    // 顺时针为正
    int tile;                  // 0/1
    float tile_spacing;        // 平铺间距，相对文字高度
    GlGpuBackend backend;
    int max_texture_mb;
    int debug_log;
} GlWatermarkConfig;

int  GlWatermarkConfigure(const GlWatermarkConfig*);
int  GlWatermarkGetConfig(GlWatermarkConfig*);
void GlWatermarkResetConfig();
bool GlWatermarkIsAvailable();
const char* GlWatermarkLastError();
int  GlWatermark(const unsigned char* src, int width, int height,
                 unsigned char* dst);
```

文字由库内 5×7 ASCII 点阵字库生成纹理；小写字母按大写渲染，不支持的字符显示为 `?`。水印支持中心定位、旋转、颜色、透明度和平铺。`center_x/center_y` 使用左上角原点，`height` 是图像高度比例。需要 OpenGL 3.3，无 CPU 回退；GPU 不可用或配置非法时返回 -1，原因由 `GlWatermarkLastError()` 返回。

### 12.5 GPU HDR → SDR 色调映射

`GlHdr2Sdr*` / `GlToneMapHdr2Sdr()`（`opengl/glhdr2sdr.h`）把 PQ/HLG 16 位样本或 Radiance 线性浮点像素离屏色调映射为 8 位 sRGB，接口与 CPU 的 `ImageHdr::ToneMapHdr2Sdr()` / `ToneMapRadiance2Sdr()` 对齐，但**不读取** `IMAGE_HDR_*` 或 `imageConfig.txt`；调用方可用 `ImageHdr::ResolveToneMapOptions()` 解析后填入配置。

```cpp
typedef enum GlHdr2SdrTransfer {
    GL_HDR2SDR_TRANSFER_PQ = 0,
    GL_HDR2SDR_TRANSFER_HLG = 1,
    GL_HDR2SDR_TRANSFER_LINEAR = 2
} GlHdr2SdrTransfer;

typedef enum GlHdr2SdrOperator {
    GL_HDR2SDR_BT2390 = 0,
    GL_HDR2SDR_REINHARD = 1,
    GL_HDR2SDR_NONE = 2
} GlHdr2SdrOperator;

typedef struct GlHdr2SdrConfig {
    int struct_size;
    int enabled;
    GlHdr2SdrOperator op;
    float target_nits;       // SDR 漫反射白，1..10000
    float source_peak_nits;  // 0 = 自动测量内容
    float exposure;          // stops，[-20, 20]
} GlHdr2SdrConfig;

int    GlHdr2SdrConfigure(const GlHdr2SdrConfig*);
int    GlHdr2SdrGetConfig(GlHdr2SdrConfig*);
void   GlHdr2SdrResetConfig();
bool   GlHdr2SdrIsAvailable();
const char* GlHdr2SdrLastError();
size_t GlHdr2SdrOutputSize(int width, int height, int dstChannels);

int GlToneMapHdr2Sdr(const uint16_t* src, int width, int height,
                      int srcChannels, int srcStride, int bitsPerChannel,
                      bool bt2020Primaries, GlHdr2SdrTransfer transfer,
                      unsigned char* dst, int dstChannels);
int GlToneMapRadiance2Sdr(const float* src, int width, int height,
                           int srcChannels, unsigned char* dst,
                           int dstChannels);
```

- 默认配置与 CPU 一致：启用、BT.2390、100 nit、自动峰值、0 EV；`GlHdr2SdrConfigure()` 校验失败时保留原配置。
- `GlToneMapHdr2Sdr()` 只接受 PQ/HLG，样本为低位对齐的 9..16 位整数；PQ 自动峰值按内容测量，HLG 自动峰值固定 1000 nit 且不乘曝光（与 CPU 一致）。Radiance 约定 `1.0 = 100 nit`。
- `dstChannels` 取 3（RGB24）或 4（RGBA8）；输出行紧密、top-down。RGBA 输入的 alpha 会保留，RGB 输入输出不透明 alpha。
- `GlHdr2SdrOutputSize()` 返回紧凑输出字节数；`GlHdr2SdrIsAvailable()` 检查 GPU 开关、OpenGL 3.3 与着色器。
- 与 CPU 结果逐像素比较的测试容差为 ±2 码值；需要 OpenGL 3.3，无 CPU 回退，失败返回 -1 并由 `GlHdr2SdrLastError()` 说明原因。
- 本接口只做离屏渲染，不修改 `ImageReader` 的读取路径。

## 13. 日志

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

另有一套库内部的 OpenGL 调试日志 `GlLog()`（`opengl/gl_debug.h`），**非公开 API**，仅供库内使用。受 `GlSetDebugEnabled()` 控制（默认关闭，`IMAGEVIEW_GL_DEBUG` 环境变量或 Anime4K 初始化可开启），输出到 `gl_debug.log`，且不会自动换行。

## 14. 性能统计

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

## 15. 使用注意事项

1. **格式参数类型**：向 `Mat` 构造传格式时必须是 `Format::ImgFormat`，`int` 会命中通道重载（见 5.5）。
2. **参数顺序**：`Mat(cols, rows, ...)` 是宽、高；`Rect` 中 `x` 为列、`y` 为行。
3. **深拷贝语义**：`Mat` 赋值/传参是浅拷贝，需要独立数据时显式 `Clone()`；ROI 与父图共享内存。
4. **空图检查**：`ImRead`/`ImReadAll` 失败返回空，`Data()`/`At()` 在空图上会断言。
5. **缓冲区大小**：`ImConvertFormat`/`ImScale`/`ImRotate`/`ImDenoise` 不校验缓冲区，调用方必须按 `CalculateImageSize()` 预分配。
6. **灰度**：`ImConvertFormat` 不支持灰度源；`ImRead` 的灰度结果需要先扩展。
7. **平面 YUV**：不要用 `At`/`ptr`，改用 `Pixel` 接口；YUV 的 `Clone()` 要求连续缓冲区。
8. **零拷贝生命周期**：`Mat::Adopt` 会接管 `ImageBuffer::owner`；不要手动释放已交给 `Adopt` 的内存，也不要在借用型 `ImageBuffer`（`owner == nullptr`）失效后继续使用对应 `Mat`。
9. **GPU 路径**：GPU 失败会自动回退 CPU；`GlScale`/`GlDenoise`/`GlVideoPostProcess` 在未配置时返回 -1，属正常行为。
10. **线程**：无窗口 GL 上下文的获取是进程内串行的；`ImRead` 的裸指针重载使用函数内静态缓冲区，不适合多线程并发调用。
