# 插件去 imagecore 改造方案（自有格式模型 + 边界转换）

> 目标：`imagegl-plugin` 不再依赖 ImageViewLib 的 `imagecore`（`imageformat.*` / `imagecolormatrix.h`），改为自己定义像素格式与图像属性；app 与插件之间只在**传递时**做一次格式转换，转换由 app 侧完成（它本来就有完整的格式系统），插件只认自己声明的格式。

> **实施状态（2026-12-04）**：P0 与 P1 已在 `imagegl-plugin` 落地并通过验收——`third_party/imagecore/` 已删除，插件自有 `PixelFormat`（11 个可达格式）+ `FormatAttrs` 属性表，格式表由 60+ 裁到 11，`GlFormatConvert` 与 `GlTexture::Create` 已支持行 pitch；`ivplugin-bench` 三组基线校验和（`1267463` / `1267266` / `5067051`）与零拷贝 client 路径全部未变，非紧排 stride 的等价性已实测（详见文末「实施记录」）。P2（色彩属性 overlay / 能力协商）尚未开始。

---

## 目录

- [结论先行](#结论先行)
- [现状测绘](#现状测绘)
- [设计原则](#设计原则)
- [插件侧改造](#插件侧改造)
- [传递层：谁在什么时候转换](#传递层谁在什么时候转换)
- [与零拷贝的配合](#与零拷贝的配合)
- [兼容性与版本](#兼容性与版本)
- [实施步骤与验收](#实施步骤与验收)
- [测试计划](#测试计划)
- [风险与对策](#风险与对策)
- [工作量估算](#工作量估算)
- [待决策项](#待决策项)

---

## 结论先行

| 问题 | 结论 |
|------|------|
| 插件真的用到 imagecore 的什么？ | **一个枚举 + 一个函数**：`Format::ImgFormat` 枚举值当标签用，`Format::CalculateImageSize` 调用 1 次。761 行的 `imageformat.cpp` 里其余 23 个函数、以及 `imagecolormatrix.h` 的进程级矩阵解析，都是"被链接进来但没被真正需要"。 |
| 能直接删掉吗？ | 能。`glformattrans.cpp` 里那张 **60 多种格式**的映射表里，绝大多数在线上协议中根本没有对应值（`IVP_FORMAT_*` 只有 17 个），app 也从来不会传——属于"可达性为零的死表"。 |
| 格式和属性怎么定义？ | 插件内新增 `ImageGL::PixelFormat`（自有枚举，数值与 `IVP_FORMAT_*` 对齐并由 `static_assert` 钉死）+ `ImageGL::FormatAttrs`（自有属性表：通道、位深、平面数、平面比例、是否 packed）。 |
| 谁做转换？ | **app 侧，装包进 arena 之前**。它拥有完整的 `Format::ImgFormat` 与 CPU 转换器；转换目标就是 arena 平面，因此不额外多一次整幅拷贝。插件对不认识的格式返回 `IVP_STATUS_UNSUPPORTED`，app 已有"回落 CPU 路径"的模式。 |
| 线上协议要改吗？ | P0/P1 **不用改**。`IvpBufferDesc` 已有 `format / width / height / channels / stride / size`，足够描述 17 个格式。需要额外携带的属性（YUV 矩阵、range）留到 P2，通过 config 尾部 overlay 扩展，不碰 pinned 的 SDK。 |

净收益：插件与 ImageViewLib 彻底解耦（格式契约归插件所有）、删掉 761 行重复的格式元数据与 60 项死表、消除"两边枚举必须同步"的隐性耦合。**DLL 体积变化可以忽略**（`imageformat.cpp` 编成机器码只有几十 KB），这不是本方案的目的。

---

## 现状测绘

### imagecore 里有什么

| 文件 | 规模 | 内容 |
|------|------|------|
| `third_party/imagecore/imageformat.h` | 305 行 | `Format::ImgFormat` 枚举（约 90 个值：文件格式 / YUV 各子采样 / 打包 RGB / 灰度 / Bayer），以及尺寸、步长、分类、能力、扩展名等 24 个函数声明 |
| `third_party/imagecore/imageformat.cpp` | 761 行 | 上述函数的实现：格式名表、扩展名表、能力表、位深/步长/尺寸计算、Tiled NV12 的 Morton 编解码 |
| `third_party/imagecore/imagecolormatrix.h` | 111 行 | 头文件内联的 `GetYuvColorMatrix()`：进程级解析 `IMAGE_YUV_COLOR_MATRIX` 环境变量 / `imageConfig.txt`，决定 BT.601/709/2020 |

CMake 里以 `IMAGECORE_SRC` 整目录编进 `ImageGL` 静态库，并把该目录加进 `PUBLIC` include 路径——所以"插件依赖 imagecore"是编译期事实，不只是概念上的。

### 插件真正的使用点

| 符号 | 使用点 | 次数 | 是否真的需要 |
|------|--------|------|--------------|
| `Format::ImgFormat` 枚举值 | `imagegl_plugin_entry.cpp`（`ToImgFormat`）、`glformattrans.cpp`（60+ case）、`glsdr2hdr.cpp`（3 处） | 枚举标签 | 需要"格式标识"，但不需要这套枚举本身 |
| `Format::IMAGE_FORMAT_NONE` | 入口做"未知格式"哨兵 | 4 | 用一个 `Unknown = 0` 即可 |
| `Format::CalculateImageSize` | `glformattrans.cpp:617` 算 `srcBytes` | 1 | 可由自有属性表算 |
| `GetYuvColorMatrix()` | `glformattrans.cpp` 着色器 uniform 注入 | 2 | 需要矩阵系数，但不需要"进程级 env 解析"这种机制 |
| 其余 23 个函数（能力、扩展名、Tiled、Morton、Bayer 分类…） | 无 | 0 | 不需要 |

### 死表有多大

`glformattrans.cpp` 的格式分支覆盖 60 多种 `IMAGE_FORMAT_*`，而线上协议能表达的只有 17 个：

```text
IVP_FORMAT_RGBA8=1  RGB8=2  BGRA8=3  BGR8=4  GRAY8=5  GRAY16=6
RGBA16=7  RGBA16F=8  RGB32F=9  RGB16=10  RGBA32F=11
NV12=16  NV21=17  I420=18  YUY2=19  P010=20  RGB10LE=21
```

也就是说 `IMAGE_FORMAT_Y410 / Y416 / P208 / NV16 / NV11 / 411P / YV24 / AYUV / VYUY / BAYER* / RGB565 / AR30 …` 这些分支**任何路径都到不了**：host 侧 `FillRgbaBuffer` 只会填 RGBA8，`imageplugin_client` 也只实现了 `Scale` / `Restore`。它们是从 ImageViewLib 整体搬过来时顺带带进插件的。

---

## 设计原则

1. **唯一契约是线上格式枚举**：`IVP_FORMAT_*` 是两边共同的词汇表，插件只实现它声明支持的子集，其余一律 `UNSUPPORTED`——不再"理解" app 内部那套 90 值的枚举。
2. **属性由插件自有表定义**：格式一旦确定，通道数、位深、平面布局、每平面尺寸比例、是否 packed 全部由插件自己的 `FormatAttrs` 表给出；外部只需要传 `format + w + h + stride + size`。
3. **转换发生在边界，且只发生一次**：app 在写入 arena 之前把源图转成"插件要的格式"（直接写进目标平面，零额外拷贝）；插件内部不再做格式适配，也不再从环境变量"猜"颜色矩阵。

---

## 插件侧改造

### 自有格式枚举

新增 `src/imageformat_internal.h`（命名带 `internal` 是因为它是插件实现细节，不是对外 API）：

```cpp
namespace ImageGL
{
// Numeric values mirror IVP_FORMAT_* so the wire mapping is a checked cast,
// but this enum is the plugin's own: adding a format here never requires
// touching ImageViewLib, and the SDK values are pinned by assert below.
enum class PixelFormat : int
{
    Unknown  = 0,
    RGBA8    = 1,   RGB8   = 2,   BGRA8  = 3,   BGR8   = 4,
    GRAY8    = 5,   GRAY16 = 6,
    RGBA16   = 7,   RGBA16F = 8,  RGB32F = 9,   RGB16  = 10,  RGBA32F = 11,
    NV12     = 16,  NV21   = 17,  I420   = 18,  YUY2   = 19,
    P010     = 20,  RGB10LE = 21,
};

// Attributes the plugin needs to interpret a buffer. Everything here is a
// function of the format alone (stride and plane offsets come from the
// descriptor), so the table is static and lives next to the enum.
struct FormatAttrs
{
    int  depth;        // bits per component: 8 / 10 / 12 / 16 / 32(float)
    int  planes;       // 1 packed, 2 semi-planar, 3 planar
    int  planeW[3];    // luma plane divisor for width  (1, or 2 for 4:2:0)
    int  planeH[3];    // luma plane divisor for height (1, or 2 for 4:2:0)
    int  bytesPerSample;   // 1 / 2 / 4
    bool packed;       // true: one interleaved plane
    bool hasAlpha;
};

const FormatAttrs* Describe(PixelFormat format);          // nullptr => Unknown
// Bytes of one plane, honoring an explicit row stride (0 = tight).
size_t PlaneBytes(PixelFormat format, int plane, int w, int h, size_t stride);
size_t TotalBytes(PixelFormat format, int w, int h);      // tight total
}
```

数值与 `IVP_FORMAT_*` 对齐只做一件事——让边界映射可以写成一行 `static_cast` 并让不一致在编译期炸出来：

```cpp
static_assert(static_cast<int>(PixelFormat::RGBA8)  == IVP_FORMAT_RGBA8,  "wire drift");
static_assert(static_cast<int>(PixelFormat::RGB10LE) == IVP_FORMAT_RGB10LE, "wire drift");
```

注意：这里依赖的是 `imageplugin/types.h`（插件本来就该依赖的 SDK），**不是** ImageViewLib。这是本方案与现状的关键差别。

### 入口映射

`imagegl_plugin_entry.cpp` 的 `ToImgFormat()` 保留结构，只换目标类型：

```cpp
PixelFormat ToPixelFormat(uint32_t wire)
{
    switch (wire)
    {
    case IVP_FORMAT_RGBA8:   return PixelFormat::RGBA8;
    // ... 17 个分支，与 SDK 一一对应
    default:                 return PixelFormat::Unknown;
    }
}
```

`InvokeFormatConvert` / `InvokeSdr2Hdr` 里原来的 `== Format::IMAGE_FORMAT_NONE` 判断改成 `== PixelFormat::Unknown`。

### glformattrans 的裁剪

- 签名从 `int srcFormat, int dstFormat` 改为 `PixelFormat`，并**补上 stride 参数**（`IvpBufferDesc` 本来就有 `stride`，现在插件却无法处理非紧排数据）：

```cpp
int GlFormatConvert(const unsigned char* src, PixelFormat srcFormat,
                    int width, int height, size_t srcStride,
                    unsigned char* dst, PixelFormat dstFormat,
                    size_t dstStride);
bool GlFormatConvertSupported(PixelFormat src, PixelFormat dst);
size_t GlFormatConvertOutputSize(PixelFormat dst, int w, int h, size_t stride);
```

- 删掉 60 多项里线上到不了的分支（AYUV/VYUY/YV24/NV16/NV11/411P/P208/BAYER/RGB565/AR30/XRGB4…），只保留 17 个 wire 格式到 `OutputLayout` 的映射。删掉的分支原本也只能由"app 直传该格式"触发，而 app 的 client 从未传过。
- 未知格式走原有的失败路径，错误文本明确写"unsupported source format 0x%x"，方便定位。

### 颜色矩阵

现状是 `GetYuvColorMatrix()` 在进程内静态解析一次：读沙箱的环境变量、再读沙箱工作目录下的 `imageConfig.txt`。这有两个问题——沙箱是被 spawn 的子进程，CWD 与用户所见不一定一致；且矩阵是全局的，无法支持"同一批次里 601/709 混排"。

改成两级：

1. **默认值**：插件内保留一份常量表（BT.601/709/2020 的 `Kr/Kb` 与 limited/full range 系数），默认 BT.601 limited——与今天的行为一致。
2. **请求级覆盖**（P2）：由 app 通过 config 尾部 overlay 传入（见[传递层](#传递层谁在什么时候转换)），插件按请求选择矩阵，真值表在插件内部。

`imagecolormatrix.h` 不再从 imagecore 取，而是把"常量表 + 选择"搬进 `src/color_matrix.h`（约 40 行，去掉 env/文件解析）。

### CMake 与目录清理

```cmake
# 删除
file(GLOB IMAGECORE_SRC ... third_party/imagecore/*.cpp)
add_library(ImageGL STATIC ${OPENGL_SRC} ${IMAGECORE_SRC} ${SHADER_STRING_SOURCE})
target_include_directories(ImageGL PUBLIC ... third_party/imagecore)

# 变成
add_library(ImageGL STATIC ${OPENGL_SRC} ${SHADER_STRING_SOURCE})
target_include_directories(ImageGL PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
```

物理删除 `third_party/imagecore/`（3 个文件），并在 README/CMake 注释里把"依赖 ImageViewLib 核心切片"这句改掉。

---

## 传递层：谁在什么时候转换

### 属性够不够过线

`IvpBufferDesc` 现有字段能表达什么：

| 属性 | 承载位置 | 是否够用 |
|------|----------|----------|
| 像素格式 | `desc.format`（`IVP_FORMAT_*`） | 够 |
| 宽 / 高 | `desc.width` / `desc.height` | 够 |
| 通道数 | `desc.channels` | 够（packed 时也可由格式推导） |
| 行步长 | `desc.stride`（0 = 紧排） | 够，但**插件当前没用** |
| 缓冲字节 | `desc.size`（输出为容量） | 够 |
| 位深 / 平面数 / 平面比例 | 由 `format` 隐含 | 够（每个 wire 格式完全确定布局） |
| 颜色矩阵 / range / chroma 位置 | **无** | 不够，需扩展 |
| alpha 预乘、行方向 | 无 | 约定为"不预乘、top-down" |

结论：17 个格式的**几何属性全部够用**，缺的只是色彩属性，且只在 YUV 进 GPU 时才需要。

### 转换放在哪一侧

| 方案 | 转换位置 | 优点 | 缺点 |
|------|----------|------|------|
| A（推荐） | **app 侧**，写入 arena 之前 | app 已有完整 `Format::ImgFormat` + CPU 转换器；直接写进目标平面，零额外拷贝；插件只认 17 个格式 | app 需要按插件能力决定目标格式 |
| B | host 运行库内 | 对 app 透明 | `imageplugin_runtime` 刻意不链接 ImageViewLib，为这个把整库拉进来不划算；且多一次中转拷贝 |
| C | 插件内部 | 传输最简单 | 正是要被删掉的 imagecore 依赖 |

方案 A 的落地形态：

```text
app 打开图片 → Mat(srcFormat)
        │  ① 选目标格式：插件声明支持什么就用什么（scale/restore 目前只有 RGBA8）
        ▼
AllocatePluginTarget(dstFormat, w, h)      → arena 平面（尺寸按格式算，NV12 是 w*h*3/2）
        │  ② 转换直接写进 arena：ConvertImageMatInto(src, plane, dstFormat)
        ▼
Scale/Restore/…  →  插件拿到 PixelFormat::RGBA8 的紧排（或带 stride）数据
```

② 这一步同时承担了"搬运"，所以相对今天不增加任何拷贝——今天也是这一次转换，只是目标格式恒为 RGBA8。

`ConvertImageMatInto` 已经是"写进调用者给的 Mat"，天然支持任意目标格式；`AllocatePluginTarget` 目前写死 RGBA8，需要泛化成 `AllocatePluginTarget(int format, int w, int h)`，尺寸交给 ImageViewLib 的 `Format::CalculateImageSize` 算（app 侧可以合法用 imagecore）。

### 能力协商

三档，按需要选：

| 方案 | 做法 | 成本 | 适用 |
|------|------|------|------|
| A0 | host 内固定表：`scale/restore → RGBA8` | 约 10 行 | **当前就该用**：只有 2 个 op、1 个格式 |
| A1 | 私有 `IVP_MSG_FORMATS(0x0101)`：插件回 17 位格式位图 + per-op 掩码，host 缓存，client 暴露 `SupportsFormat(op, fmt)` | 约 120 行（host/沙箱/入口/协议扩展头） | 第二个格式真正上线时 |
| A2 | 每 op 的 config 里带"可接受格式列表" | 中 | 不推荐（把静态能力塞进每次调用） |

建议：**先 A0，等真有第二个格式再上 A1**。A1 的消息号与结构同样放进 `plugins/plugin_wire_ext.h`（与 ATTACH 同一套协商思路），老插件不回就视为"只支持 RGBA8"。

### 缺的属性怎么补（P2）

不碰 SDK 的做法：**config 尾部 overlay**。`IvpInvokePayload.config_size` 由 host 控制，插件按 `config_size` 校验，多出来的尾部字节对只认 SDK 结构的插件无害：

```cpp
// plugin_wire_ext.h
typedef struct IvImageAttrsOverlay
{
    uint32_t struct_size;    // sizeof(IvImageAttrsOverlay) —— 尾部探针
    uint32_t magic;          // 'IAO1'，防止把别的尾部数据误认成它
    uint32_t color_matrix;   // 0=BT601 1=BT709 2=BT2020
    uint32_t range;          // 0=limited 1=full
    uint32_t chroma_siting;  // 0=MPEG2(left) 1=JPEG(center)
    uint32_t reserved;
} IvImageAttrsOverlay;
```

插件读法：`config_size >= sizeof(SdkConfig) + sizeof(overlay)` 且尾部 `struct_size`/`magic` 匹配才采纳，否则用默认值。这样"新 host + 旧插件""旧 host + 新插件"都能跑。

---

## 与零拷贝的配合

转换位置直接决定拷几次：

| 做法 | 整幅拷贝次数 | 说明 |
|------|--------------|------|
| 先转到临时 Mat，再拷进 arena | 2 | 转换写一次、搬运再读一次 |
| **直接转进 arena 平面**（推荐） | 1 | `ImConvertFormat` 的目标指针就是 arena |
| 传到插件再转 | 1 + 1 | 插件内还要再写一遍自己的中间纹理，且要恢复 imagecore 依赖 |

所以"传递时做转换"必须落在 **arena 之前**，这也是现有 `ConvertImageMatInto` 的形状。插件侧只需要保证：

- `desc.stride` 被真正使用（新增 stride 参数），非紧排数据不再算错行；
- 共享缓冲和堆缓冲走同一条路径（插件只看到 `data + stride`，不知道背后是 arena 还是管道来的暂存区）。

---

## 兼容性与版本

| 面 | 变化 | 影响 |
|----|------|------|
| 线上协议 | 无变化（`IVP_FORMAT_*` 用法不变） | 新旧 host / 沙箱可任意配对 |
| 插件 ABI | 无变化（仍 `ivPluginGetApiV2`，`IvpBufferDesc` 不动） | app 无需改 ABI 相关代码 |
| `ImageGL` 静态库 API | `GlFormatConvert*` 的格式参数由 `int` 变 `PixelFormat`，并新增 stride 参数 | 仅本仓库内的插件入口消费；若仓库外还有 `ImageGL` 使用者需同步（当前无） |
| 格式覆盖 | 60+ → 17 | 只影响 `IVP_OP_FORMAT_CONVERT`，而 app 从未调用 |
| 环境变量 | `IMAGE_YUV_COLOR_MATRIX` / `imageConfig.txt` 在插件内失效（P2 由请求级属性取代） | 文档需注明 |

---

## 实施步骤与验收

### P0 — 插件内自有格式模型（不改行为）

1. 新增 `src/imageformat_internal.h/.cpp`：`PixelFormat` + `FormatAttrs` 表 + `Describe/PlaneBytes/TotalBytes`。
2. `glformattrans` / `glsdr2hdr` / 入口改用 `PixelFormat`，case 标签一一改名（先不删分支，保证行为不变）。
3. `Format::CalculateImageSize` → `TotalBytes`；`Format::IMAGE_FORMAT_NONE` → `PixelFormat::Unknown`。
4. 删除 `third_party/imagecore/` 与 CMake 引用；`imagecolormatrix.h` 内容搬进 `src/color_matrix.h`。

**验收**：`imagegl_plugin.dll` 编译通过；`ivplugin-bench --iters 6` 与 `--client` 的校验和与基线一致（`1267463` / `1267266` / `5067051`）；`dumpbin /exports` 仍只有一个导出符号。

### P1 — 裁剪到 wire 格式集

1. 删除 60+ 里线上到不了的格式分支，保留 17 个。
2. 未知格式统一返回 `IVP_STATUS_UNSUPPORTED` + 明确文本。
3. `GlFormatConvert` 增加 stride 参数，`glformattrans` 内按 `desc.stride` 上传。

**验收**：RGBA8/NV12/I420/YUY2/P010 等仍可转换（用 `ivplugin-bench` 或临时小工具跑一组格式对）；非紧排输入（stride = align(w*4, 64)）结果与紧排一致。

### P2 — 边界能力与色彩属性

1. `IvImageAttrsOverlay`（config 尾部）+ 插件内矩阵选择；`imageConfig.txt` 依赖移除。
2. 需要时再加 `IVP_MSG_FORMATS` 能力协商；app 侧 `AllocatePluginTarget(format, w, h)` 泛化。
3. 文档更新（`doc/imageviewer-plugin-design.md` 的格式章节 + 本文档的状态标记）。

**验收**：601/709 两张不同矩阵的 YUV 输入得到不同且正确的 RGB；旧插件 + 新 host 仍按 BT.601 工作。

---

## 测试计划

| 项 | 方法 | 通过标准 |
|----|------|----------|
| 像素回归 | `ivplugin-bench --iters 6`、`--client --iters 5`、4K→8K、960×540@4x | 三组校验和全部命中基线 |
| 零拷贝未退化 | `--client` 对比 `--iters` 中位耗时 | 不超过基线 +3% |
| 未知格式 | 构造 `format=999` 的调用 | 返回 `UNSUPPORTED`，沙箱不崩、会话不断 |
| 非紧排 stride | 传入 stride=align(w*4,64) | 与紧排输出逐字节一致 |
| 导出符号 | `dumpbin /exports imagegl_plugin.dll` | 仅 `ivPluginGetApiV2` |
| 二进制体积 | 改造前后 DLL 大小 | 记录数值，不作为门槛（预期仅小幅下降） |
| 构建配置 | Release/Debug、/MT 静态 CRT | 无新增警告（插件侧 `/W3`） |

---

## 风险与对策

| 风险 | 影响 | 对策 |
|------|------|------|
| 删格式分支时误删仍在用的（如 `RGB10LE`、`RGBA16`） | SDR2HDR / HDR2SDR 失败 | 以 wire 枚举为白名单逐个比对；为 17 个格式各写一条用例 |
| `ImageGL` 静态库签名变更影响仓库外使用者 | 编译失败 | 当前仅插件入口使用；如担心，可先加 `PixelFormat` 重载、旧 `int` 版本转调并逐步废弃 |
| 非紧排 stride 引入回归 | 花屏 | P1 单列测试项，用 64 字节对齐 stride 做 A/B |
| 色彩矩阵默认值变化 | YUV 结果偏色 | 默认保持 BT.601 limited（与今天一致），差异只在 P2 显式传参时出现 |
| 沙箱仍有 `imageConfig.txt` 旧习惯 | 用户以为改文件生效 | 文档写明"插件不再读取该文件"，改由 app 侧传参 |

---

## 工作量估算

| 阶段 | 内容 | 估时 |
|------|------|------|
| P0 | 自有枚举/属性表 + 全量改名 + 删 imagecore | 2–3 人日 |
| P1 | table 裁剪 + stride 支持 + 格式用例 | 2 人日 |
| P2 | overlay 属性 + 矩阵选择 + 能力协商（可选） | 2–3 人日 |
| 合计 | | **6–8 人日** |

---

## 待决策项

- **D1**：`IVP_OP_FORMAT_CONVERT` 是否接受"从 60 格式缩到 17 格式"？建议接受——app 从未调用该 op，缩表不减少任何现有能力。
- **D2**：`GlFormatConvert` 是否直接改成 `PixelFormat` + stride 参数（破坏 `ImageGL` 现有签名）？建议改，仅本仓库消费。
- **D3**：色彩矩阵现在过线还是留到 P2？建议留到 P2，但要**先删掉**插件内的 env/文件解析，避免两套机制并存。
- **D4**：能力协商是否现在就做？建议先 A0（host 内固定表），第二个格式上线时再补 `IVP_MSG_FORMATS`。
- **D5**：`IVP_OP_SDR2HDR` / `HDR2SDR` 等未接线的 op 是否保留？建议保留（插件能力完整），但只保证 17 个 wire 格式下的可达路径正确。

---

## 实施记录（P0 + P1 已落地）

### 插件侧改动（`D:\VSCode\sourcecode\imagegl-plugin`）

| 文件 | 改动 |
|------|------|
| `src/imageformat_internal.h/.cpp` | **新增**。`enum class PixelFormat`（`Unknown` + 11 个可达格式，数值与 `IVP_FORMAT_*` 对齐）；`FormatAttrs` / `PlaneAttrs` 属性表；`Describe` / `PlaneStride` / `PlaneBytes` / `TotalBytes` / `FormatName`。整张表集中在一处，平面尺寸与偏移由属性推导。 |
| `src/color_matrix.h` | **新增**。YUV 矩阵解析从 `imagecolormatrix.h` 原样搬迁（env → `imageConfig.txt` → BT.601），行为不变。未按 D3 提前删除，理由见下。 |
| `src/glformattrans.cpp` | `getPlaneDesc` 由属性表推导（原 ~95 行 switch 删除）；`selectShaderName` 由 60+ 分支裁到 11；`EncodeRgbToYuv` 只留 NV12/P010/YUY2；上传路径由属性驱动单分支；新增 stride/unpack 与 pack row length。 |
| `src/glformattrans.h` | `GlFormatConvert(src, PixelFormat, w, h, srcStride, dst, PixelFormat, dstStride)`；`GlFormatConvertOutputSize(PixelFormat, w, h, dstStride)`；`GlFormatConvertSupported(PixelFormat, PixelFormat)`。 |
| `src/glsdr2hdr.h/.cpp` | 格式参数改为 `PixelFormat`，回落转换走 `PixelFormat::RGBA8`。 |
| `src/glrender.h/.cpp` | `GlTexture::Create()` 增加 `unpackRowLength`（默认 0）。**关键**：原实现无条件把 `GL_UNPACK_ROW_LENGTH` 置 0，导致外部设置的 stride 被覆盖，非紧排上传不可能正确。 |
| `src/imagegl_plugin_entry.cpp` | `ToImgFormat` → `ToPixelFormat`；12 条 `static_assert` 把 `PixelFormat` 与 `IVP_FORMAT_*` 钉死（唯一同时可见两侧头的翻译单元）；`FORMAT_CONVERT` 传 `desc.stride`；新增 `RequireTightRows` 在 opcode 边界拒绝非紧排 stride。 |
| `CMakeLists.txt` | 去掉 `IMAGECORE_SRC` 与 `third_party/imagecore` include；`utils/`（前序改动迁出的 `log.*` / `perfstat.*`）纳入源文件与头文件路径——否则插件库无法编译。 |
| `third_party/imagecore/` | **已删除**（`imageformat.h` / `imageformat.cpp` / `imagecolormatrix.h`）。 |

### 与方案的偏差

1. **stride 目前只对 `FORMAT_CONVERT` 生效**。`SCALE` / `RESTORE` / `DENOISE` 等 op 内部把输入当作紧排整幅纹理（Anime4K 管线写死 `w*h*4`），给它们一个带 pitch 的 stride 会静默切图。P1 不扩展这些 op，而是在 `PluginInvoke` 里对这些 opcode 显式拒绝并给出可读错误（实测：`this op requires tightly packed rows (stride 7744, expected 7680)`）。
2. **色彩矩阵未删除解析逻辑**（D3 建议先删）。P0/P1 承诺"行为不变"，删掉会导致 `imageConfig.txt` 现有用户偏色；等 P2 把矩阵作为参数过线时再删，届时只有一条路径。
3. `RGB10LE` 保留在枚举里（SDR2HDR 的输出目标需要命名），但 `GlFormatConvertSupported` 对它返回 false——它不可作为转换源。

### 验收结果

| 项 | 基线 | 改后 |
|----|------|------|
| 1080p → 4K `--scale 2` | 1267463 | **1267463** |
| 960x540 → 4K `--scale 4` | 1267266 | **1267266** |
| 4K → 8K `--scale 2` | 5067051 | **5067051** |
| 零拷贝 client + arena | 1267463 | **1267463** |

耗时与改前同档（1080p→4K 约 530–570 ms，流式；client 约 530 ms）。DLL 导出仍只有 `ivPluginGetApiV2`，无告警（`/W3`）。

非紧排等价性（`ivplugin-bench` 新增 `--op convert` / `--pad N` / `--padout N`，校验和只在有效像素上采样，与行 pitch 无关）：

| 用例（1920x1080 RGBA8→RGBA8） | 校验和 |
|------|------|
| 紧排 | 314774 |
| 源 16 px 行填充（stride 7744） | 314774 |
| 目标 16 px 行填充（stride 15424） | 314774 |

三者一致，说明 stride 是纯寻址变化，没有中间拷贝、没有像素位移。

