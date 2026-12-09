# 命名规范（Naming Convention）

适用于所有第一方代码：`ImageViewLib`（common / image / io / process / utils）、`ImageViewApp/app`、`ImageViewUtils`、`ImageViewTest/UnitTest`。`ImageViewApp/plugins` 下是第三方仓库子模块（image-plugin-sdk、ivplugin-client、ivplugin-host），风格由各自仓库维护。
第三方代码（Eigen、io/ 下的子模块、imgui、uitools、plugins/image-plugin-sdk、gtest、ThirdParty、cmdline.h、xgetopt、md5）不遵循本规范，禁止修改。

## 总则

统一采用 **LLVM/Qt 风格**：类型与函数用 PascalCase，变量用 camelCase，缩写词（YUV、RGB、MD5、PSNR、FFT、GL）在名称中保持全大写。

## 1. 命名空间 — PascalCase

```
namespace Image        { class Mat; }          // 图像核心（原 NsImage）
namespace Format       { enum ImgFormat {...}; } // 格式定义（原 NsFormat）
namespace Pixel        { struct PixValue; }      // 像素读写（原 NsPixel）
namespace ImageProcess { ... }                   // 图像处理（原 NsProcess）
namespace ImageCal     { ... }                   // 频域计算（原 NsImageCal）
namespace ImageUtils   { ... }                   // 工具函数（原 NsUtils）
namespace ImageIO      { class ImageReader; }    // 编解码器（原 NsImageIO）
namespace ImageHdr     { ... }                   // HDR 读取与色调映射
namespace Application  { ... }                   // 应用层（含插件客户端）
namespace i18n         { ... }                   // 国际化（数字缩写惯例，保留小写）
```

禁止使用 `Ns` 前缀。

## 2. 类型（class / struct / enum / typedef）— PascalCase

- 使用现代 C++ 类型定义，禁止 C 风格标签与 typedef 包装：

```cpp
// 禁止
typedef struct _Rect { int x; } Rect;
typedef enum  _State { OK } State;

// 要求
struct Rect { int x; };
enum   State { OK };
```

- 类型名中的缩写词全大写：`RGBToXYZConverter`、`MD5`、`GLImageProcess`。

## 3. 枚举值

- `enum class`：值用 PascalCase（`BorderMode::Clamp`、`Interpolation::Bilinear`）。
- 传统 unscoped enum：值保留**带前缀的 SCREAMING_SNAKE**，避免同命名空间冲突：
  `IMAGE_FORMAT_NV12`、`CV_8U`、`IMG_PRO_GRAYSCALE`、`STATUS_OK`、`LOG_LEVEL_ERROR`、`TRANSFER_ALGORITHM_RAW2RGB_BILINEAR`。

## 4. 函数（自由函数与类方法）— PascalCase

```
Mat  ImRead(std::string path);
int  CalculateImageSize(unsigned width, unsigned height, int format);
bool IsYUVFormat(int format);
double CalcPSNR(...);
void Mat::CopyTo(Mat& dst) const;
```

- 缩写词保持全大写：`GetPixValueByFormat`、`RGBToYUV`、`CalcPSNR`、`GetFileMD5`、`GlInitHeadless`。
- `Im*` 前缀保留为图像高层 API 家族名（`ImRead` / `ImWrite` / `ImConvertFormat` …）。

## 5. 变量 — camelCase

### 5.1 局部变量与函数参数

```
unsigned char* srcData;
int srcFormat, dstFormat;
```

- 禁止匈牙利前缀（`p_value`、`lWidth`）、禁止 snake_case（`elem_sz`）、禁止全大写参数名（`APPCtx`）。

### 5.2 类/结构体私有成员 — camelCase + 尾下划线

```cpp
class Mat {
    int rows_;
    int cols_;
    std::shared_ptr<DataBase> dataPtr_;
};
```

- 禁止 `m_` 前缀（`m_skip` → `skip_`）。

### 5.3 POD/聚合结构体公开成员 — 纯 camelCase（无后缀）

```cpp
struct ImageBufferView { unsigned char* data; int width; int height; int format; };
struct AppContext      { bool showFps = false; AppStatus appStatus = STATUS_OK; };
```

## 6. 常量与全局变量

- 编译期/静态常量：`k` 前缀 + PascalCase —— `kMaxRecentFiles`、`kBins`、`constexpr double kPi`。
- 全局变量：`g_` 前缀 —— `g_imageTraceFlag`、`g_defaultLogLevel`。
- 宏：SCREAMING_SNAKE —— `IMAGE_TRACE_FLAG_LOG`、`LOG_LEVEL_MAX`。

## 7. 头文件

- include guard 宏与文件名一致：`imageformat.h` → `IMAGEFORMAT_H`。
- 禁止在头文件中 `using namespace std;`（存量遗留待清理，新代码禁止）。
