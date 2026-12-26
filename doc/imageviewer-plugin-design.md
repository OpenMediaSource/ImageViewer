# ImageViewer 插件方案设计（进程外插件与零拷贝图像传输）

ImageViewer 的 GPU 加速能力（Anime4K 超分、Restore、格式转换等）不在主程序里，而是以**独立进程 + 动态库插件**的形式接入：主程序通过一根管道驱动一个沙箱进程，沙箱再加载插件 DLL 并调用它的 C ABI。本文说明这套方案的分层、契约、传输实现、线程与错误模型、插件性能查询，以及 app 侧如何接入。

---

## 目录

- [设计目标](#设计目标)
- [为什么是进程外](#为什么是进程外)
- [分层架构](#分层架构)
- [目录与构建产物](#目录与构建产物)
- [三层契约](#三层契约)
  - [插件 C ABI](#插件-c-abi)
  - [线上协议](#线上协议)
  - [Host C ABI](#host-c-abi)
- [进程与句柄模型](#进程与句柄模型)
- [数据传输：三代实现](#数据传输三代实现)
- [共享 arena（零拷贝）](#共享-arena零拷贝)
- [图像内存管理](#图像内存管理)
- [一次调用的完整时序](#一次调用的完整时序)
- [线程模型与错误处理](#线程模型与错误处理)
- [应用侧接入](#应用侧接入)
- [内存与资源预算](#内存与资源预算)
- [配置项与环境变量](#配置项与环境变量)
- [性能实测](#性能实测)
- [插件性能数据：查询而不是埋点](#插件性能数据查询而不是埋点)
  - [契约扩展](#契约扩展)
  - [插件侧实现](#插件侧实现)
  - [客户端 API](#客户端-api)
  - [应用侧接入](#应用侧接入)
  - [线程、时序与开销](#线程时序与开销)
  - [兼容性](#兼容性)
  - [实施拆分与文件清单](#实施拆分与文件清单)
- [诊断工具 ivplugin-bench](#诊断工具-ivplugin-bench)
- [扩展指引](#扩展指引)
- [兼容性与版本策略](#兼容性与版本策略)
- [已知限制与后续方向](#已知限制与后续方向)
- [相关文件索引](#相关文件索引)

---

## 设计目标

- **崩溃与卡死隔离**：GPU 驱动、着色器编译、显存耗尽可能让进程直接崩掉。插件在独立进程里运行，最坏情况只损失这一次调用，查看器本体和用户未保存的作业状态不受影响。
- **不共享 C++ 运行时**：插件仓库（`imagegl-plugin`）自带 glad/glfw 和一小份 ImageViewLib 核心代码副本，与主程序不共享任何 C++ 类型、STL 容器或 CRT 状态。跨边界的一切都是 POD + 固定宽度整数。
- **传输开销可控**：图像动辄几十到上百 MB，4K/8K 场景下"每次调用把整幅图来回搬三遍"会直接吃掉几百毫秒。方案要求传输层不产生冗余拷贝，并最终在 Windows 上做到 app 内存与沙箱内存**同一块物理页**。
- **可选依赖**：插件缺失、版本不匹配、沙箱启动失败时，查看器其余功能必须完整可用，只把相关菜单项置灰。
- **可诊断**：传输性能不能靠 GUI 里的一个总耗时猜，需要一个能单独跑、能对比前后实现的基准工具。

---

## 为什么是进程外

GPU 加速代码原本直接编译进 app（`ImageGL` 模块在 `ImageViewLib` 里）。把它拆成"独立进程 + DLL"不是免费的，代价就是跨边界传输图像——这也正是本文后半部分要解决的问题。收益端有三条：

| 维度 | 进程内 DLL | 进程外插件（当前方案） |
|------|------------|------------------------|
| 插件崩溃/卡死 | 整个查看器一起挂 | 只丢一次调用，宿主可重建 |
| C++ ABI | 必须与主程序同编译器、同 CRT、同 STL | 只需 POD + C ABI，插件可独立构建 |
| 构建与分发 | 插件改动要重编整个 app | 插件 DLL 可单独替换（`IMAGEVIEWER_PLUGIN_DLL` 暂存） |
| GPU 驱动状态 | 与主程序共享 GL 上下文，互相干扰 | 沙箱自带无头上下文，互不影响 |
| 传输成本 | 0 | 需要设计（本文的流式 + 共享 arena） |

结论：隔离与可替换性值得付出传输成本，但传输成本必须被压到"可忽略"——这就是第 5～7 节的全部内容。第三代实现下，1080p→4K 的跨进程开销已经小于 Anime4K 本身的 GPU 时间。

---

## 分层架构

```text
ImageViewApp.exe
  ├ superres_job / restore_job      —— 作业线程：取图、转 RGBA、编码落盘
  ├ app.cpp                         —— 菜单可用性（HasOp / Available）
  ▼
ImagePluginClient                   ivplugin-client/include/imageplugin_client.h
  Scale / Restore / AllocateArena / ReleaseArena
  ▼  host.h
IvpHost 运行库                       ivplugin-client/src/imageplugin_host.cpp
  spawn、握手、分帧收发、RESULT 流式落盘、arena 管理
  ▼  stdin / stdout 管道（+ 共享内存 section）
ivplugin-host.exe（沙箱）             ivplugin-host/sandbox/ivplugin_host.cpp
  通用桥接：帧解析 → IvpInvokeRequest → 插件 invoke() → RESULT
  ▼  进程内 C ABI（plugin.h）
imagegl_plugin.dll                   imagegl-plugin 仓库
  ivPluginGetApiV1 → ImageGL::GlScale / GlRestore / ...
  无头 OpenGL 上下文 + Anime4K 着色器
```

关键点：**沙箱是通用的**。它不认识 Anime4K，只把 `opcode + config blob + buffers` 转成 `IvpPluginApi::invoke`。换一个插件 DLL，沙箱代码一行不改。

---

## 目录与构建产物

```text
ImageViewApp/plugins/
├── image-plugin-sdk/            # 子模块 sdk-v1.5.0，C ABI + 线协议 + 扩展位 + 性能快照
│   └── include/imageplugin/
│       ├── types.h              # 状态码、角色、格式、opcode、描述符
│       ├── process.h            # 帧头、消息类型、HELLO/INVOKE/RESULT/CANCEL 布局
│       ├── wire_ext.h           # 协商式传输扩展位（流式输出、共享 arena、ATTACH）
│       ├── plugin.h             # 插件导出表（ABI v1）
│       ├── host.h               # 宿主侧 API（ivp_host_*）
│       └── configs.h            # 定长配置 blob（Scale/Restore/Denoise/...）
├── ivplugin-client/             # 子模块：客户端运行时 imageplugin_runtime
│   ├── include/imageplugin_client.h, plugin_format.h, ivplugin_log.h
│   └── src/imageplugin_host.cpp, imageplugin_client.cpp
└── ivplugin-host/               # 子模块：沙箱与基准
    ├── sandbox/ivplugin_host.cpp   # 通用桥接可执行文件
    └── bench/ivplugin_bench.cpp    # 传输诊断（EXCLUDE_FROM_ALL）
```

CMake 产物与依赖关系：

| 目标 | 类型 | 说明 |
|------|------|------|
| `imageplugin_runtime` | 静态库 | `ivplugin-client` 子模块，公开依赖 `ImagePluginSdk`；本仓只补 `IVPLUGIN_USE_EXTERNAL_LOG` 接入 `log.h` |
| `ivplugin-host` | 可执行 | `ivplugin-host` 子模块，沙箱，随包分发，输出固定到 app 同目录 |
| `ivplugin-bench` | 可执行 | `ivplugin-host` 子模块，`EXCLUDE_FROM_ALL`，仅开发期构建 |
| `ImageViewApp` | 可执行 | 链接 `ImagePluginSdk imageplugin_runtime` |

三个插件子模块的消费方式与 `IVPLUGIN_SDK_DIR` / `IVPLUGIN_CLIENT_DIR` 的指向见 `ImageViewApp/CMakeLists.txt`；两处仓库各自独立发版，app 只跟随子模块指针。

插件 DLL 不打进主工程源码树，而是构建时"暂存"到输出目录：

```bash
cmake -S . -B build-x64 -G "Visual Studio 17 2022" -A x64 \
      -DIMAGEVIEWER_PLUGIN_DLL=D:/code/imagegl-plugin/build/Release/imagegl_plugin.dll
```

`POST_BUILD` 会把它复制到 `<app>/plugins/imagegl/imagegl_plugin.dll`，只是开发期方便本地自测。绿色包（`package_ImageViewApp_portable`，见 `cmake/package.cmake`）只通过 `UTILS_EXES` 收集沙箱 `ivplugin-host`，**不复制** `<app>/plugins`、插件 DLL 与 `imagegl_plugin.lic`：插件与许可证由 imagegl-plugin 仓库独立发布，两个仓库互不干涉。

插件侧的发版入口是插件仓的 `package_imagegl_plugin` 目标，产物 `imagegl-plugin-<arch>-<version>.zip` 解包即为 `plugins/imagegl/{imagegl_plugin.dll, imagegl_plugin.lic}`，直接覆盖到 `ImageViewerApp.exe` 同级目录即可。

> 协议扩展位自 SDK 1.1.0 起归契约所有（`<imageplugin/wire_ext.h>`），沙箱与客户端各自从 SDK 取用，谁也不依赖谁；`ivplugin-client` 里只留一个转发用的 `plugin_wire_ext.h`，arena 分配器反而挪到了 `imageplugin_client.h`（它是运行时行为，不是协议）。

---

## 三层契约

### 插件 C ABI

插件 DLL 只导出一个符号：

```cpp
extern "C" IVP_PLUGIN_EXPORT const IvpPluginApi* ivPluginGetApiV1(uint32_t host_abi_version);
```

- `IVP_PLUGIN_ABI_VERSION = 1`（SDK 1.x 三条契约同为 v1）。宿主低于此版本、返回 NULL、或返回表的 `abi_version` 不匹配都被拒绝。
- `IvpPluginApi`（56 字节）：`info / create / destroy / invoke / cancel / last_error`。
- 调用语义：`create` 一次，之后每个 INVOKE 转一次 `invoke`；`cancel` 是尽力而为（沙箱在主线程解析帧，调用期间无法真正打断 `invoke`）。
- 缓冲指针（`IvpBuffer::data`）**只在 `invoke` 调用期间有效**，插件不得保存。
- 所有结构体带 `struct_size`，只能追加字段。

opcode 与配置 kind 成对出现（`types.h` / `configs.h`）：

| opcode | config | 缓冲约定 |
|--------|--------|----------|
| `IVP_OP_FORMAT_CONVERT` (1) | `IvpFormatConvertConfig` | [0] 输入，[1] 输出 |
| `IVP_OP_SCALE` (2) | `IvpScaleConfig` | 同上 |
| `IVP_OP_DENOISE` (3) | `IvpDenoiseConfig` | 同上 |
| `IVP_OP_RESTORE` (4) | `IvpRestoreConfig` | 同上 |
| `IVP_OP_DEBLUR` (5) | `IvpDeblurConfig` | 同上 |
| `IVP_OP_POSTPROCESS` (6) | `IvpVideoPostConfig` | 同上 |
| `IVP_OP_WATERMARK` (7) | `IvpWatermarkConfig` | 同上 |
| `IVP_OP_SDR2HDR` (8) | `IvpSdr2HdrConfig` | 输出为 packed RGB10 LE |
| `IVP_OP_HDR2SDR` (9) | `IvpHdr2SdrConfig` | 输出 RGB24/RGBA8 |

当前参考实现 `imagegl_plugin.dll` 自报 `imageviewer.gpu 1.0.0`，capabilities 为 `0x000001ff`（9 个 op 全支持）。

### 线上协议

一帧 = 20 字节帧头 + `payload_size` 字节载荷：

```c
struct IvpFrameHeader {          // 20 字节
    uint32_t magic;              // 'IVP1'
    uint16_t protocol_version;   // 1
    uint16_t header_size;
    uint16_t message_type;
    uint16_t flags;
    uint32_t request_id;
    uint32_t payload_size;
};
```

消息类型：`HELLO(1) / HELLO_ACK(2) / INVOKE(3) / RESULT(4) / CANCEL(5) / PING(6) / PONG(7) / SHUTDOWN(8)`。

INVOKE 载荷的布局（所有 offset 相对载荷首字节）：

```text
IvpInvokePayload (32)
IvpBufferDesc[buffer_count] (48 each)
config bytes        (config_size，位于 config_offset)
buffer bytes        (每个 desc.offset / desc.size)
```

RESULT 载荷：

```text
IvpResultPayload (272，含 status + error_text[256])
IvpBufferDesc[output_count]     # 只回输出，保持原始相对顺序
output bytes                     # 每个 desc.offset / desc.size
```

握手协商的三项：`protocol_version`、`plugin_abi_version`、`max_payload_bytes`（默认 256 MiB，双方取小）；`capabilities` 由插件上报，宿主据此决定菜单是否可用。

### Host C ABI

`host.h` 的 API 是纯 C，`IvpHost` 不透明：

```c
IvpStatus ivp_host_create(const IvpHostOptions*, IvpHost**);
IvpStatus ivp_host_info(IvpHost*, IvpHostInfo*);
IvpStatus ivp_host_invoke(IvpHost*, const IvpInvokeCall*, IvpInvokeResult*);
IvpStatus ivp_host_cancel(IvpHost*, uint32_t request_id);
IvpStatus ivp_host_cancel_current(IvpHost*);
IvpStatus ivp_host_shutdown(IvpHost*);
void      ivp_host_destroy(IvpHost*);
```

一个 `IvpHost` 严格对应一个沙箱进程 + 一个插件实例。`ivp_host_invoke` 是同步阻塞的，内部用 `invokeMutex` 串行化；`ivp_host_cancel_current` 允许从其他线程调用（UI 的取消按钮）。

客户端运行时在其之上补了两个**扩展函数**（声明在 `imageplugin_client.h`，实现在 `imageplugin_host.cpp`）：

```c
void* ivp_host_arena_alloc(IvpHost* host, size_t size);
void  ivp_host_arena_free(IvpHost* host, void* ptr);
```

### 客户端多插件与优先级调度

`ImagePluginClient` 现在维护一组 `IvpHost`，每个插件条目对应自己的沙箱进程；某个插件崩溃、超时或缺少算子不会影响其他条目。

- **发现顺序**：`IMAGEVIEWER_PLUGIN_MANIFEST`（显式指定，缺失或解析失败直接显示 `plugins.conf` 诊断行，不回退）→ `<exeDir>/plugins/plugins.conf` → 无清单时保留旧版单插件探测（`IMAGEVIEWER_PLUGIN_DLL` / `IMAGEVIEWER_PLUGIN_DIR` / `plugins/imagegl/` → `plugins/` → `<exeDir>/`）。
- **清单**：`[id]` 段配置 `path=`、`sandbox=`、`priority=`（默认 0，越大越优先）和 `op.<name>=<priority>`；`name` 支持 `format_convert`、`scale`、`denoise`、`restore`、`deblur`、`postprocess`、`watermark`、`sdr2hdr`、`hdr2sdr` 或数字 opcode。相对路径以 `<exeDir>` 为基准；未知键、坏数字、重复段、缺少 `path=` 汇总到诊断行。
- **环境变量**：`IMAGEVIEWER_PLUGIN_SANDBOX` 覆盖所有条目的沙箱；`IMAGEVIEWER_PLUGIN_DLL` 覆盖 `imagegl` 条目或按优先级 0 追加；`IMAGEVIEWER_PLUGIN_DIR` 仅旧版探测使用。
- **调度**：按有效优先级降序（`op.<name>` 覆盖默认 `priority`，并列保持清单顺序），跳过未声明对应 `IVP_CAP_*` 的宿主。选中后的业务失败不回退次优插件；`TIMEOUT / IO_ERROR / PROTOCOL_ERROR` 只销毁当前宿主，2 秒冷却后在下次操作重试。
- **聚合语义**：`Available()` 为任一宿主可用，`HasOp()` 为任一可用宿主声明该算子，`Capabilities()` 按位或，`LastError()` 汇总最近失败或全部不可用原因。
- **Arena 归属**：每个宿主有独立共享 arena；`AllocateArenaFor(opcode, bytes)` 从将执行该算子的宿主分配，`ReleaseArena(ptr)` 遍历所有宿主并由各自区间校验决定归属。旧的 `AllocateArena(bytes)` 保留为兼容路径。
- **重载与并发**：`ReloadPlugin(id)` 只重建该条目，清单中移除时保留不可用诊断行；空 id 或 `plugins.conf` 诊断行执行全量重新发现。每个宿主用生命周期锁串行创建/销毁、`invokeMutex` 串行调用、`shared_mutex` 保护句柄生命周期；`CancelCurrent()` 仍可从 UI 线程并发调用，不等待 invoke。新加入的 id 需要全量重载或重启。

---

## 进程与句柄模型

Windows 侧的启动流程：

1. 先创建共享 arena 的 section（必须在 spawn 之前，句柄才能被子进程继承）。
2. `CreatePipe` 两根匿名管道：父写子读（stdin）、子写父读（stdout）。
3. 打开 `NUL` 作为子进程 stderr——协议只走 stdin/stdout，日志写 stderr 不得混入字节。
4. `STARTUPINFOEXA` + `PROC_THREAD_ATTRIBUTE_HANDLE_LIST` 只列出四个句柄：stdin、stdout、stderr、arena section；配合 `EXTENDED_STARTUPINFO_PRESENT` 启动，其余可继承句柄一律不外泄。
5. `CREATE_NO_WINDOW | CREATE_SUSPENDED` 创建，放进带 `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` 的 Job 对象，再 `ResumeThread`——宿主进程崩溃时内核会连带杀掉沙箱，不留孤儿进程。
6. 父进程立刻关掉自己那一端的子句柄。

Linux 侧走 `fork/exec + dup2 + /dev/null`，`SIGKILL` + `waitpid` 兜底（此时不提供共享内存，只有流式路径）。

---

## 数据传输：三代实现

### 第一代：整帧中转（已废弃）

每次调用两个方向各走一遍"整帧 materialize"：

```text
app 内存 ──memcpy──▶ host payload vector ──WriteFile──▶ 管道
                                   （内核拷贝）
沙箱 fread ──memcpy──▶ body vector ──切片指针──▶ 插件
插件写回 ──memcpy──▶ result vector ──fwrite──▶ 管道
host ReadAll ──memcpy──▶ reply vector ──memcpy──▶ app 内存
```

即每个方向 **3 次 CPU 整幅拷贝 + 2 次内核管道拷贝**。除此之外还有几个实测出来的问题：

- 输出缓冲的**容量**被当作数据上传并零初始化——1080p→4K 每次白写 33 MB。
- 沙箱在 reader 线程里同步调 `api->invoke`，`CANCEL` 帧要等 `invoke` 返回才会被读到，取消实际不生效。
- 调用超时后 `IvpHost::shutdownDone` 变成粘滞状态，client 从此刻起永久返回 transport error，只能重启 app。
- `CreateProcessA(..., TRUE, ...)` 全量继承句柄。
- `IVP_BUFFER_FLAG_QUERY_SIZE` 只存在于文档里，没有任何实现。

### 第二代：流式收发（当前基线）

改动集中在"帧不再 materialize"：

- **host 侧**：`SendInvokeFrame` 分段写——帧头、`IvpInvokePayload + 描述符 + config` 拼成一个小 header 块一次写出，然后**每个输入缓冲直接从调用者内存 `WriteFile`**。输出只发描述符（`IVP_BUFFER_FLAG_OMIT_DATA`），容量不再上线。
- **sandbox 侧**：`PayloadReader` 增量读（`SkipTo` / `Read` / `DrainRest`），配置和描述符先读，每个输入缓冲直接读进 `StagingArena` 的对应区域——插件拿到的指针就指向这块，切片本身就是零拷贝。RESULT 阶段直接从 arena `WriteExact` 回去，不再有第二份 result 缓冲。
- **回程**：host 的 reader 线程通过 `IvpReplySink`（原子指针，`done` 由 `cvMutex` 保护）把 RESULT **直接 `RawRead` 进调用者的输出缓冲**。
- **兼容协商**：沙箱在 HELLO_ACK 置 `IVP_ACK_FLAG_STREAM_OUTPUTS`，host 据此决定走新布局；旧沙箱不置位则退回旧布局（补零块）。
- **超时自愈**：`TIMEOUT / IO_ERROR / PROTOCOL_ERROR` 时 client 退役并销毁当前宿主（保留其他插件），2 秒冷却后下次调用重新 spawn。

`StagingArena` 的取舍：`new uint8_t[]` 分配（不零初始化）、高水位只增不减、64 字节对齐、进程内全局唯一。容量按本次调用的输入总长和输出总容量取最大值，重复调用不再分配。

这一代已经取消了"整帧 materialize"，一个方向只剩管道本身的内核拷贝（读入时直接落进沙箱 arena）。再往下要让这一次也消失——两端跑在同一块 section 上，即下一节。

---

## 共享 arena（零拷贝）

### 建立

```text
host                                              sandbox
 ├ CreateFileMappingW(INVALID_HANDLE_VALUE, PAGE_READWRITE, 512MB)
 ├ MapViewOfFile  ──► arenaBase / arenaSize
 ├ CreateProcess(句柄白名单含 section)  ──────────► 进程启动
 ├ HELLO ───────────────────────────────────────►
 │◄────────────────────────── HELLO_ACK(flags |= SHARED_ARENA)
 ├ ATTACH{IvpAttachPayload: handle, size} ──────►
 │                                     MapViewOfFile(同一 section)
 │◄────────────────────────────────────── PONG(0)
 └ arenaReady = true
```

- 默认 512 MiB，`IMAGEVIEWER_PLUGIN_ARENA_MB` 覆盖；**负数表示关闭**（纯流式）。
- section 是 pagefile 支撑的（`INVALID_HANDLE_VALUE`），不落盘、不需要文件路径。
- `IVP_MSG_ATTACH = 0x0100`，避开 SDK 已用消息号；载荷 `IvpAttachPayload{struct_size, flags, handle, size}`。
- 沙箱只有在**成功映射之后**才回 PONG；host 收到 PONG 才置 `arenaReady`。attach 失败只发错误帧，会话继续走流式。
- 沙箱在 HELLO_ACK 里声明 `IVP_ACK_FLAG_SHARED_ARENA` 之前不会收到 ATTACH，因此旧沙箱不会看到未知消息。

### 描述符语义

复用 `IvpBufferDesc` 的两个已有字段，不新增结构：

| 字段 | 普通缓冲 | 共享缓冲 |
|------|----------|----------|
| `flags` | 0（或 `OMIT_DATA`） | `IVP_BUFFER_FLAG_SHARED` (0x20000000) |
| `offset` | 载荷内字节偏移 | **arena 内偏移** |
| 线上字节 | 有 | **无**（输入输出都没有） |

沙箱侧解析：`buffers[i].data = gArenaBase + desc.offset`，并做 `offset + size <= arenaSize` 边界检查；插件对这块内存读写就是直接读写宿主进程的映射。RESULT 里回显的描述符保留 `SHARED` 位与 arena 偏移，host 据此不再读线上字节。

### 分配器

宿主侧是一个 bump 分配器，两个水位：

- `arenaPersistent`：应用通过 `ivp_host_arena_alloc` 长期持有的区域（一张图的输入/输出平面）。
- `arenaTempEnd`：本次 invoke 的临时暂存高水位（调用者给的是堆内存时，host 仍要把它落到 arena 才能共享）。

规则：

- 临时区从 `max(arenaPersistent, arenaTempEnd)` 起算，`arenaMutex` 保护整个布局过程，因此两个 job 线程不会拿到同一段内存。
- `arenaPersistent` 只在"租约归零"时回卷到 0，`arenaLeases` 由 `alloc/free` 成对维护。
- **临时区在每次调用结束后立即回卷**（`arenaTempEnd = 0`）：RESULT 收完那一刻它就已经死了。否则一个"永远传堆内存"的调用方会把临时区一段段吃掉，十几次调用后静默降级成流式；回卷后下一次临时区从 `arenaPersistent` 之后重新开始，不会和应用持有的块重叠。
- `ivp_host_arena_free` 先做 `ArenaPointer` 边界校验：来自上一个（因超时被销毁的）宿主的指针不会误减当前宿主的租约。
- `ivp_host_destroy` 时若仍有租约，**故意不 unmap**——应用可能还持有指向该映射的 `Mat`，交给进程退出回收比踩已释放映射安全。

### 内存序

管道的 `WriteFile`/`ReadFile` 本身提供同步，但代码里仍显式放了 `atomic_thread_fence(seq_cst)`：host 在发 INVOKE 之前发布 arena 写入，沙箱在发 RESULT 之前发布插件写入，回程 host 读完描述符后取回。

### 零拷贝的边界

必须说清楚"零"到哪一层：

```text
解码出的 Mat ──格式转换(必要)──▶ arena 中的 RGBA8 平面 ──0 拷贝──▶ 插件
                                                              │
                                         （插件内部 texture 上传 / 回读各一次）
                                                              ▼
app 的 arena 目标 Mat ◀──0 拷贝── RESULT 描述符（像素原地不动）
```

- **消除的是**：跨进程的整帧搬运（host↔沙箱两个方向）。
- **保留的是**：源图到 RGBA8 的格式转换（这是语义需要的，不是冗余拷贝），以及插件内部的 GPU 上传/回读（要消掉它得共享 GL 纹理，见"后续方向"）。

---

## 图像内存管理

一次调用里其实有四种"图像内存"，很容易混在一起：应用自己的 `Mat`、跨进程的共享 arena、沙箱内部的暂存区、插件内部的显存。这一节把它们分开，按"谁分配、谁释放、活多久、能做/不能做什么"逐条说明。

### 像素的完整旅程

以 1080p → 4K 的 Upscale 为例，每一格都标出分配者与这次调用付出的拷贝次数：

| # | 阶段 | 像素所在 | 分配者 | 本次调用拷贝 |
|---|------|----------|--------|--------------|
| 1 | 解码 | `Image::Mat`（ImageViewLib `ImageBuffer`，堆） | `Image::ImRead` | — |
| 2 | 转 RGBA | arena 平面 A（`Mat` 背书） | `AllocatePluginTarget` → `ivp_host_arena_alloc` | 1 次写（格式转换，兼作搬运） |
| 3 | 装描述符 | `IvpHostBuffer` / `IvpBufferDesc`（仅指针） | 调用栈 | 0（不拷像素） |
| 4 | 上线 | 共享时：0 字节；非共享时：host 临时区 | host | 0 / 1 次 |
| 5 | 沙箱接收 | 共享时：映射同一段；非共享时：`StagingArena` | 沙箱 | 0（共享）/ 由管道读入（非共享） |
| 6 | 插件处理 | 就是第 5 步那块 | — | 0（GPU 上传是插件自己的事） |
| 7 | 回程 | 共享时：arena 平面 B 原地；非共享时：管道流进调用者缓冲 | 宿主 / 沙箱 | 0 / 1 次 |
| 8 | 作业结果 | arena 平面 B（`Mat` 持有租约） | 同上 | 0 |
| 9 | 编码落盘 | 读第 8 步 | — | — |

对比改造前：第 2 步原本是"新建一张 RGBA `Mat` + 转换"，随后第 4 步再整幅 `memcpy` 进 payload；第 7 步则是先回 arena 再整幅 `memcpy` 回调用者。现在这两次整幅搬运都不存在了。

### 所有权总表

| 内存 | 分配 | 释放 | 有效范围 | 铁律 |
|------|------|------|----------|------|
| 解码得到的 `Mat` | ImageIO / `ImRead` | `Mat` 析构（`shared_ptr` 引用计数） | 到 `Mat` 销毁 | 与插件无关，不会被跨进程引用 |
| arena 平面（应用背书） | `ivp_host_arena_alloc` | `ImageBuffer` 的 owner deleter → `ivp_host_arena_free` | 到 `Mat` 销毁 | 转移路径唯一：`Wrap` → `Adopt`，只能释放一次 |
| host 临时区 | 宿主内部 bump 分配 | 宿主自己（每次调用结束回卷） | 单次调用 | 调用者看不到，也不该看到 |
| 沙箱 `StagingArena` | 沙箱进程 `new uint8_t[]` | 沙箱进程生命周期（高水位不收缩） | 跨调用复用 | 只装非共享缓冲 |
| `IvpBuffer::data` | 以上其一（或映射） | 不是它的责任 | 仅 `invoke` 期间 | 插件不得 free、不得保存 |

三条铁律展开：

1. **插件对 `data` 只有读写权**：不 `free`/`delete`/`munmap`，不存进成员变量、不塞进异步队列、不交给别的线程延后使用。`invoke` 返回后这块内存随时可能被复用。
2. **宿主不接管调用者缓冲的所有权**：它只写、只读，从不释放应用传进来的指针；应用侧的 arena 块也必须由应用自己归还。
3. **arena 指针只属于创建它的那个 host**：host 因超时被销毁后，旧指针即使还映射着也不再被承认（`ivp_host_arena_free` 会做 `ArenaPointer` 边界校验后直接忽略），新 host 有自己的一份映射。

### 分配策略与降级顺序

应用申请目标平面时，按下面的顺序退化，任何一步失败都不会让作业失败，只是少一层优化：

```text
① 应用显式申请 arena 平面         AllocatePluginTarget → AllocateArena
       │ arena 未就绪（旧沙箱 / Linux / IMAGEVIEWER_PLUGIN_ARENA_MB<0 / 装不下）
       ▼
② 普通堆 Mat                      Image::Mat(w, h, RGBA)
       │ host 侧发现指针不在 arena
       ▼
③ host 落到自己的临时区 + memcpy   仍不发像素上管道
       │ 连临时区也装不下（例如 8K→16K）
       ▼
④ 整帧流式                        像素走管道，功能不受影响，只是慢
```

判定"指针是否在 arena"用的是地址区间比较（`ArenaPointer`），不依赖任何标记位，因此应用不需要告诉宿主"我给的是不是共享内存"。

### 对齐、stride 与尺寸约定

- **基址 64 字节对齐**：`Align64` 分配，保证每个平面落在缓存行边界上，也满足后续可能的 SIMD/GPU 映射要求。
- **stride 紧排**：`stride = width * 4`，RGBA8 无行尾填充。`FillRgbaBuffer` 与 `AllocatePluginTarget` 用的是同一个公式，不会错位。
- **`desc.size` 的方向性**：输入描述符的 `size` 是**有效字节数**；输出描述符的 `size` 是**容量**，插件可以回填更小的 `size`/`stride`（例如只写了一部分行），宿主会把实际值夹到容量以内再回给调用方。
- **`Mat::Adopt` 的接受条件**：1/3/4 通道、8 bit、`ImageBuffer::Valid()` 通过——`size >= stride*(h-1) + rowBytes`，且 `stride >= TightStride(w, ch)`。不满足就退回堆分配，不会产出半残的 `Mat`。
- **插件侧假设 RGBA8**：`Anime4KPipeline` 与中间缓冲按 `w*h*4` 处理，所以源图必须转成 RGBA8；`RGB24`、`RGBA16` 等直传会算错行宽。

### 生命周期与失效点

| 时刻 | 什么会失效 |
|------|------------|
| `invoke` 返回 | `IvpBuffer::data` 全部失效（可能被子进程复用） |
| 本次调用 RESULT 收完 | host 临时区回卷，下次调用从 `arenaPersistent` 之后重新分配 |
| `Mat` 析构 | 对应 arena 块归还；当租约计数归零，`arenaPersistent` 与临时水位一起回卷到 0 |
| host 超时被销毁 | 沙箱进程被杀、管道关闭；**已有映射故意不 unmap**，因为应用可能还持有指向它的 `Mat` |
| app 退出 | `Shutdown` → destroy；仍有租约时映射交给操作系统回收 |

"故意不 unmap"是刻意的取舍：立刻 unmap 会让仍在界面上的结果图变成野指针，而进程退出本来就会回收，泄漏一次比崩溃划算。

### 并发

- `arenaMutex` 保护分配器的**布局**过程（两个水位、租约计数、边界校验）；alloc 与"每次调用的临时暂存布局"互斥，两个 job 线程不会拿到同一段内存。
- `invokeMutex` 串行化对同一个沙箱的调用；`writeMutex` 只保护管道写。
- `Mat` 的析构可能发生在任意线程（job worker），因此 `ReleaseArena` 必须是线程安全的——它靠 `arenaMutex` 做到。
- 但**插件实例本身不保证并发**：同一时刻只有一个 `invoke` 在飞，需要并行就得每个实例一个沙箱进程。

### 容量规划与失败表现

| 情形 | 结果 |
|------|------|
| 单次输入+输出 ≤ arena | 全零拷贝 |
| 单次超过 arena | host 逐缓冲判断，装得下的仍共享，装不下的走流式；不会整体退化 |
| 应用长期持有大 `Mat` | 租约不归零 → 水位上涨 → 后续申请可能失败 → 自动退回堆分配（功能正常，性能下降） |
| arena 关闭（`-1`） | 全流式，校验和与零拷贝路径一致 |
| 非共享缓冲单块 > 256 MiB | 超过协商的 `max_payload_bytes`，沙箱直接拒绝（错误帧）；**共享缓冲不受此限**，因为它不产出线上字节 |

### 排查清单

| 现象 | 常见原因 |
|------|----------|
| 结果图半幅/斜切 | 插件按 `w*4` 而不是 `desc.stride` 算行宽（或反过来改了 stride 却没回填） |
| 输出全黑但 status OK | 插件没写共享缓冲就返回；或把容量当成了有效尺寸 |
| 偶发崩溃在处理后 | 插件保存了 `data` 指针，`invoke` 返回后仍在用 |
| 每次调用越来越慢 | 应用侧的 arena `Mat` 泄漏，租约不归零，水位持续上涨直到退回堆分配 |
| 日志报 "arena unavailable" | 沙箱太旧、Linux 构建、或 `IMAGEVIEWER_PLUGIN_ARENA_MB` 为负 |
| 内存占用只增不减 | `StagingArena` / arena 的高水位特性：只在不销毁进程的前提下复用，不主动还给系统 |

---

## 一次调用的完整时序

以 app 里"Upscale to 4K"为例（输入 1080p，输出 4K）：

```text
superres_job (worker thread)
 1. AllocatePluginTarget(srcW, srcH)        → arena 平面 A（64 字节对齐）
 2. ConvertImageMatInto(src, A, RGBA)       → 源图直接转进 A（无中间 Mat）
 3. AllocatePluginTarget(dstW, dstH)        → arena 平面 B（4K，33 MB）
 4. Scale(A.data, ..., B.data, ...)         → ImagePluginClient
      │
      ├─ ivp_host_invoke：
      │    ArenaPointer(A) / ArenaPointer(B) 均为真 → 两个缓冲都标 SHARED
      │    载荷只剩"帧头 + 描述符 + config"，payloadSize ≈ 700 字节
      │    fence → SendInvokeFrame（不写任何像素字节）
      │
      ├─ 沙箱：读帧 → 解析描述符 → buffers[0].data = base+A_off
      │        buffers[1].data = base+B_off → api->invoke(...)
      │        插件（Anime4K）直接在 B 上写出 4K 结果
      │        fence → 回 RESULT：272 + 2×48 字节描述符，无像素字节
      │
      └─ host reader 线程：StreamResult 识别 SHARED 输出，
                          source == buffer.output → **不 memcpy**，
                          只把 desc.size/stride 回填
 5. output = B（Mat 持有 arena owner）
 6. WriteImageFile(output, ...)             → 正常编码落盘
 7. Mat 析构 → owner deleter → ivp_host_arena_free → 租约归零 → 水位回卷
```

若第 4 步发现有一个缓冲不在 arena（例如 arena 装不下 8K 输出），host 会把它落到临时区并 `memcpy` 一次进 arena，仍不发像素上管道；若连临时区也装不下，整体退回流式布局（像素走管道），上层无感知。

---

## 线程模型与错误处理

### 宿主侧

| 线程 | 职责 |
|------|------|
| 调用线程（job worker） | 组装 INVOKE、注册 `IvpReplySink`、等待 `done`/超时 |
| reader 线程（每 host 一个） | 循环读帧；命中当前 sink 的 RESULT 就地流式写出，其余入队并 `notify_all` |

- `invokeMutex` 串行化调用；`writeMutex` 串行化写管道（控制帧与 INVOKE 不会交错）。
- `sink` 是原子指针，只在调用线程还阻塞在 `ivp_host_invoke` 内时被 reader 解引用；超时路径**先清 sink 再 `StopHost`**（kill + join），避免 reader 写进已出栈的栈帧。
- `broken` 标记管道已断或子进程退出；下一次调用直接返回 `IVP_STATUS_IO_ERROR`。

### 沙箱侧

- 单线程主循环：读帧 → 分发 → 回帧。`INVOKE` 走增量解析路径，其余消息整帧读入（都很小）。
- 结构性错误（描述符越界、区域乱序、载荷超限）一律"发错误帧然后退出进程"，宁可让宿主重建，也不留一个字节流错位的会话。
- 退出前 `api->destroy` + `UnmapViewOfFile` + 卸载 DLL。

### 状态码分层

插件用自己的 `IvpStatus` 表达业务失败（`IVP_STATUS_INVALID_ARGUMENT`、`IVP_STATUS_BACKEND_ERROR` 等），宿主侧只关心两类：

- `IvpInvokeResult::transport_status`：进程/分帧层失败（`TIMEOUT`、`IO_ERROR`、`PROTOCOL_ERROR`）。
- `IvpInvokeResult::plugin_status`：插件返回的状态，附 `error_text`。

client 对 transport 失败做"销毁 + 复位"，对 plugin 失败只上报错误文本，不重建进程。

### 取消的真实语义

`ivp_host_cancel_current` 从 UI 线程发一个 `CANCEL` 帧。沙箱在主循环里解析它并调 `api->cancel(instance, request_id)`——但此时主线程正阻塞在 `invoke` 里，这个帧要等 `invoke` 返回才会被读到。所以当前实现中取消对**正在执行的 GPU 调用无效**，真正让作业停下来的是：

- job 层的 `Cancelled()` 检查（在调用前后各一次），
- `ivp_host_invoke` 的超时（client 配置 120 s）。

要真正打断，需要沙箱把 `invoke` 放到工作线程、主线程专职读帧——这是后续可以做的改动，但会引入插件实例的并发约束（ABI 虽允许"不同实例重入"，同一实例仍可能串行）。

---

## 应用侧接入

### 启动与可用性

```cpp
// app.cpp
void Initialize() {
    i18n::Init();
    Plugins::GetImagePluginClient().Initialize();   // 尽力而为，失败不影响启动
    ...
}
```

`Initialize()` 解析沙箱与插件路径、spawn 沙箱、完成 HELLO（+ ATTACH），把 `capabilities` 存进 client state。菜单据此判断：

```cpp
const bool scaleReady   = plugin.Available() && plugin.HasOp(IVP_OP_SCALE);
const bool restoreReady = plugin.Available() && plugin.HasOp(IVP_OP_RESTORE);
```

不可用时把 `enabled` 参数传 `false` 直接置灰（`MenuItem("Upscale to 4K", "", &isSuperRes, scaleReady)`）；`app.cpp` 退出时调用 `Shutdown()`（SHUTDOWN + destroy）。

### 路径发现顺序

1. 沙箱：`IMAGEVIEWER_PLUGIN_SANDBOX` → `<exe目录>/ivplugin-host.exe`。
2. 插件：`IMAGEVIEWER_PLUGIN_DLL` → `IMAGEVIEWER_PLUGIN_DIR/imagegl_plugin.dll` → `<exe>/plugins/imagegl/` → `<exe>/plugins/` → `<exe>/`（DLL 与 app 同目录）→ `<exe>/*/plugins/imagegl/`（发布包整包解压进程序目录）。

后两种是"用户手工摆放"的常见形态：把 `imagegl_plugin.dll` 直接丢在 `ImageViewerApp.exe` 旁边，或者把 `imagegl-plugin-<arch>-<version>/` 整包解到程序目录。不认这两种，加速菜单就会一直灰着而没有任何提示。

找不到就返回 false，`LastError()` 是 "image plugin not found" / "ivplugin-host not found"，不抛异常；`LOGE` 还会把实际搜索过的路径打到 `app_debug.log`（插件初始化发生在 `SetLogOutputMode(LOG_OUTPUT_NONE)` 之前，因此这一条一定落盘）。加速菜单在不可用时直接显示原因文字，并提供"重新加载图像插件"，省掉改完目录再重启的一次往返。

### 已接入的算子

client 现在有 9 个算子方法与 9 个 `IVP_OP_*` 一一对应，UI/作业侧的落点如下：

| 算子 | client 方法 | 入口 |
| --- | --- | --- |
| `IVP_OP_FORMAT_CONVERT` | `FormatConvert` / `FormatConvertSupport` | 转换与批量转换的自动快路径（失败回落 CPU） |
| `IVP_OP_SCALE` | `Scale` | Image Accelerate「Upscale to 4K」、查看器 Scale 的 Use GPU、Batch Scale 的 Anime4K |
| `IVP_OP_RESTORE` | `Restore` | Image Accelerate「Restore」 |
| `IVP_OP_DENOISE` | `Denoise` | 查看器 Denoise 的 Bilateral (GPU) 三种算法（失败回落均值） |
| `IVP_OP_DEBLUR` | `Deblur` | 查看器 Operation「Deblur...」（无 CPU 回退，插件缺失时对话框直接说明原因） |
| `IVP_OP_POSTPROCESS` | `Postprocess` | Batch「Batch Post-process」独立批量模式（保尺寸，仅去噪 + 锐化）；Batch Scale 的「Post-process / After scaling」尾部开关 |
| `IVP_OP_WATERMARK` | `Watermark` | Batch Watermark（插件优先；插件/算子不可用时回落 CPU，插件已声明但调用失败时按文件报错） |
| `IVP_OP_SDR2HDR` | `Sdr2Hdr` | Image Accelerate/查看器 SDR to HDR |
| `IVP_OP_HDR2SDR` | `Hdr2Sdr` | Image Accelerate/查看器 HDR to SDR |

两条硬约束：

1. **没有 CPU 对应实现的算子必须"失败即报错"**。`DEBLUR` 属于这一类：`ImageViewLib` 没有去模糊 API，作业不能像 `DENOISE` 那样回落到 CPU 后静默产出未处理图像，而是 `Finish(JOB_STATUS_FAILED, "Deblur requires the imagegl plugin")`。`POSTPROCESS` 独立成批量模式后同理：每个文件失败并在结果表里给出原因，不做静默拷贝。`WATERMARK` 已有 CPU 实现，但只在插件未初始化或不声明该算子时回退；插件已声明却调用失败（许可证/GPU/参数错误）时仍按文件报错，避免掩盖 Pro 授权问题。
2. **尾部开关不能吃掉整份结果**。`POSTPROCESS` 在 Batch Scale 里是可选流水线阶段，失败只 `LOGW` 并保留缩放结果；否则一个装饰性步骤会把整个批次的图片变成失败项。

加载状态只由主 UI 的「Plugin」菜单展示，且菜单结构是"一项 = 一个插件"：`PluginRegistry` 里每个 `PluginInfo` 渲染成一个子菜单（插件名/版本、ABI 与协议版本、沙箱 PID、能力位与逐算子可用性、模块与沙箱路径、重新加载），未加载的插件保留条目并显示失败原因，因此接入第二个插件只需让它注册自己的条目，UI 不用改。该菜单不改变任何流水线行为：功能入口仍固定在 Image Accelerate 与 Batch 里，两个菜单不会出现"谁决定可用性"的分歧。

### 生命周期

```text
app 启动           Initialize() → 找路径 → spawn 沙箱 → HELLO →（ATTACH）→ 就绪
打开加速菜单        Available() + HasOp() → 决定菜单项是否可点
每次作业           Scale/Restore → 失败则上报；transport 失败则销毁 host 并复位
下次作业           Initialize() 重新 spawn（用户无感）
app 退出           Shutdown() → SHUTDOWN 帧 → destroy（kill 兜底）
```

沙箱是**常驻**的：第一次 `Initialize()` 就完成 spawn + 握手，之后每次调用只走 INVOKE/RESULT，不重复建进程。

### Arena 目标分配

```cpp
// image_job.cpp（简化，实际带边界检查与错误码）
Image::Mat AllocatePluginTarget(int width, int height) {
    const size_t stride = static_cast<size_t>(width) * 4u;
    const size_t bytes  = stride * static_cast<size_t>(height);
    unsigned char* arena = Plugins::GetImagePluginClient().AllocateArena(bytes);
    if (arena != nullptr) {
        std::shared_ptr<void> owner(arena, [](void* p) {
            Plugins::GetImagePluginClient().ReleaseArena(static_cast<unsigned char*>(p));
        });
        Image::ImageBuffer buf = Image::ImageBuffer::Wrap(
            arena, bytes, width, height, 4, stride, std::move(owner));
        Image::Mat adopted = Image::Mat::Adopt(std::move(buf));
        if (!adopted.Empty()) return adopted;
    }
    return Image::Mat(width, height,
        static_cast<Format::ImgFormat>(Format::IMAGE_FORMAT_RGBA));  // 堆兜底
}
```

三个要点：

- ownership 只经由 `ImageBuffer::Wrap` → `Mat::Adopt` → `DataExternal` 传递一次，**deleter 只会执行一次**（Adopt 拒绝时由 `Wrap` 形参析构释放，因此这里不需要也不应该再手动 `ReleaseArena`）。
- Mat 销毁可能发生在任意线程（job worker），`ReleaseArena` 内部有 `arenaMutex`，且 client state 是永不 delete 的单例，不会悬垂。
- 兜底路径是普通 `Mat`，调用方不需要区分——`Scale/Restore` 拿到非 arena 指针时 host 自动 `memcpy` 进临时区。

配套的 `ConvertImageMatInto(src, dst, RGBA, ...)` 与 `ConvertImageMat` 的唯一区别是"写进调用者给的 Mat"而不是自己 `Mat(...)`：这样源图那一次格式转换也直接落在 arena 里，省掉一张中间图。

### 两个作业

| 作业 | 目标尺寸 | 关键约束 |
|------|----------|----------|
| `superres_job` | 固定 3840×2160（`kSuperResTargetWidth/Height`）；目标达到源图 2× 及以上才走 Anime4K，否则退回 CPU bicubic | Anime4K 管线要求 ≥2× |
| `restore_job` | 与源图同尺寸 | 不做缩放，只跑 Restore 滤镜 |

两者都在 worker 线程内完成"读 → 转 RGBA（进 arena）→ 插件 → 编码落盘"，UI 线程只读状态。

> 注意：`Anime4KPipeline::Scale` 与 restore 的中间缓冲在插件侧**硬编码 `w*h*4`（RGBA8）**，所以源图必须转成 RGBA8 才能进插件，`RGB24` 直传不可行。这是插件侧的约束，不在本仓库改动范围内。

---

## 内存与资源预算

| 项 | 默认 | 说明 |
|----|------|------|
| arena 大小 | 512 MiB | `IMAGEVIEWER_PLUGIN_ARENA_MB` 调整；负数关闭 |
| 单次载荷上限 | 256 MiB | HELLO 协商，双方取小；只约束上线字节，共享缓冲不计 |
| 单次缓冲数 | 16 | `IVP_MAX_BUFFERS` |
| 错误文本 | 256 字节 | `error_text` |
| client 调用超时 | 120 s | `IvpHostOptions.invoke_timeout_ms` |
| 连接超时 | 5 s | spawn + HELLO + ATTACH |

典型占用（RGBA8）：

| 场景 | 输入 | 输出 | 同存峰值 |
|------|------|------|----------|
| 1080p → 4K | 7.9 MiB | 31.6 MiB | ≈ 40 MiB |
| 4K → 8K | 31.6 MiB | 126.6 MiB | ≈ 158 MiB |
| 8K → 16K（外推，app 当前用不到） | 126.6 MiB | 506 MiB | **超出 512 MiB，自动退回堆 + 流式** |

因此默认 512 MiB 覆盖到 4K→8K；更大规模要么调环境变量，要么就让它走兜底路径（正确性不受影响，只是回到有拷贝的传输）。

句柄与进程资源：每个 host 常驻 1 个沙箱进程 + 1 个 Job 对象 + 2 根管道 + 1 个 section。app 全程只用一个 host（单插件、单实例、串行调用）。

---

## 配置项与环境变量

| 名称 | 类型 | 作用 |
|------|------|------|
| `IMAGEVIEWER_PLUGIN_DLL` | env | 插件 DLL 绝对路径 |
| `IMAGEVIEWER_PLUGIN_DIR` | env | 插件目录（与上者二选一） |
| `IMAGEVIEWER_PLUGIN_SANDBOX` | env | 沙箱可执行文件路径 |
| `IMAGEVIEWER_PLUGIN_ARENA_MB` | env | arena 大小（MiB），负数关闭 |
| `IMAGEVIEWER_PLUGIN_DLL` | CMake cache | 构建期把 DLL 暂存到 `<app>/plugins/imagegl/` |

---

## 性能实测

同机背靠背，`ivplugin-bench`，1080p → 4K RGBA8，preset `hq-a`，取稳定后的每轮耗时：

| 传输实现 | 每轮耗时 | 校验和 |
|----------|----------|--------|
| 第一代：整帧中转 + 输出零填充 | 671 / 678 / 701 / 706 / 719 ms（中位 ≈ 700） | 1267463 |
| 第二代：流式收发 | 506 / 508 / 511 / 543 / 550 / 553 / 555 ms（≈ −25%） | 1267463 |
| 第三代：arena 零拷贝（`--client`） | 491 / 492 / 498 / 499 ms | 1267463 |
| 第二代 + 旧沙箱（降级路径） | 630 / 637 ms | 1267463 |

大载荷（4K → 8K，132 MB 输出）：

| 传输实现 | 每轮耗时 | 校验和 |
|----------|----------|--------|
| host 中转进 arena（各一次拷贝进 / 出） | 2285 / 2287 / 2387 ms | 5067051 |
| arena 零拷贝 | 2169 / 2235 / 2239 ms | 5067051 |

解读：

- 4K→8K 只快约 50 ms（≈2%），因为 Anime4K 的 GPU 时间占了绝大部分，被消掉的是 158 MB 的内存搬运。
- 1080p→4K 三代累计快了约 30%，其中"不把 33 MB 零块推上管道"贡献最大。
- 三组基准校验和（`1267463` / `1267266` / `5067051`）在所有实现下完全一致，是像素正确性的唯一硬指标。

---

## 插件性能数据：查询而不是埋点

插件耗时**不在宿主侧埋点**：在 `ImagePluginClient` 包一个 `ScopedTimer` 只能量到"排队 + 管道 + 插件返回"的总时间，看不出插件内部与 GPU 各占多少，而且会把宿主与插件的两套时钟画进同一张图。`ImageUtils::PerfTrace*` 仍然只服务本仓库自己的算子，不参与插件链路。

性能数据由**插件自己**采集，宿主通过一个新操作码按普通 INVOKE 取回结构化快照。三条路的取舍：

| 方案 | 结论 |
|------|------|
| 宿主侧 `ScopedTimer` / Perfetto 埋点 | 只测到排队 + 管道 + 总耗时，GPU 与内部分段不可知 |
| 新增 `IVP_MSG_QUERY` 帧 + 独立响应 | 要动 `process.h`、沙箱解析、host 读取线程、超时与取消语义，收益不抵复杂度 |
| **复用 INVOKE + 新 opcode**（本方案） | 沙箱零改动，复用容量/流式/arena/超时/取消全部机制，插件侧只加一个分支 |

### 通路

```text
ImageViewApp
  └─ 插件性能面板（只读缓存，不阻塞 UI）
        ▲ 1 Hz 轮询线程
        │
ImagePluginClient::QueryPerf()
        │  INVOKE  opcode = IVP_OP_QUERY_PERF
        │          config = IvpQueryPerfConfig
        │          buffers = [OUTPUT, IVP_FORMAT_BYTES, 64 KiB 容量]
        ▼
ivplugin-host（沙箱，零改动：只搬运 opcode/config/buffers）
        ▼  IvpPluginApi::invoke
imagegl_plugin.dll
  ├─ invoke 包装：steady_clock 计时 → PerfRegistry
  ├─ 可选：GL timer query → gpu_us
  └─ IVP_OP_QUERY_PERF 分支：聚合表 + 样本环序列化成 blob
```

关键点还是[线上协议](#线上协议)里那条既有语义：输出的 `desc.size` 表示插件实际写入的字节数。宿主给容量，插件回填实际长度，RESULT 只回真正的字节；配合已协商的 `IVP_BUFFER_FLAG_OMIT_DATA`，容量字节根本不上管道（沙箱在本地按容量分配约 20 KB）。

缓冲描述符这样填：

```c
IvpHostBuffer out{};
out.struct_size = sizeof(out);
out.desc.struct_size = sizeof(IvpBufferDesc);
out.desc.role     = IVP_ROLE_OUTPUT;
out.desc.format   = IVP_FORMAT_BYTES;
out.desc.width    = 1;
out.desc.height   = 1;
out.desc.channels = 1;          /* 显式给 1，别让格式表推导出 0 */
out.desc.stride   = 0;
out.desc.size     = 64 * 1024;  /* 容量 */
out.output        = snapshotBuffer;
```

`ivp_host_invoke` 返回后，`imageplugin_host.cpp` 的 RESULT 解析会把 `out.desc.size` 改成实际字节数（`buffer.desc.size = actual`），客户端直接读它就知道快照多长。64 KiB 远小于协商的 `max_payload`，不会触发沙箱的容量校验。

### 契约扩展

三处契约一起追加，`IVP_PLUGIN_ABI_VERSION` 与 `IVP_PROTOCOL_VERSION` 都不变，`image-plugin-sdk` 版本从 `1.1.0` 升到 `1.2.0`。

#### opcode 与能力位（`imageplugin/types.h`）

```c
enum
{
    IVP_OP_HDR2SDR = 9,
    IVP_OP_QUERY_PERF = 10,     /* 读取插件性能快照 */
    IVP_OP_VENDOR_BASE = 0x10000
};

IVP_CAP_QUERY_PERF = IVP_CAP_BIT(IVP_OP_QUERY_PERF)   /* 1u << 9 */

/* 不透明字节块：无像素布局，channel/stride 无意义 */
IVP_FORMAT_BYTES = 22
```

参考实现 `imagegl_plugin.dll` 的 capabilities 从 `0x000001ff` 变成 `0x000003ff`，`HasOp(IVP_OP_QUERY_PERF)` 就是界面上的唯一开关。用独立格式值而不是 `IVP_FORMAT_UNKNOWN`：沙箱与客户端都按格式表推导通道数，给"字节块"一个明确语义，避免以后加格式校验时误伤。

#### 查询配置（`imageplugin/configs.h`）

```c
// IVP_CONFIG_QUERY_PERF = 10
typedef struct IvpQueryPerfConfig
{
    uint32_t struct_size;
    uint32_t flags;          /* IVP_PERF_QUERY_* */
    uint32_t opcode_filter;  /* 0 = 全部 */
    uint32_t max_samples;    /* 逐条样本预算，0 = 不设预算（带全部保留样本） */
} IvpQueryPerfConfig;

IVP_STATIC_ASSERT(sizeof(IvpQueryPerfConfig) == 16,
    "IvpQueryPerfConfig must be 16 bytes");

enum
{
    IVP_PERF_QUERY_INCLUDE_SAMPLES = 0x1,  /* 带上逐条样本 */
    IVP_PERF_QUERY_RESET           = 0x2   /* 生成快照后清零计数与样本 */
};
```

配置里**不放绝对时间**：插件的 `steady_clock` 与宿主不同源，`since_us` 只会制造伪精度。只要"最近 N 条"，时间线横轴由宿主按收到快照的时刻铺开。

#### 快照布局（新头 `imageplugin/perf.h`）

一次查询返回一个自描述 blob，顺序固定：`IvpPerfHeader` → `IvpPerfRecord[record_count]` → `IvpPerfSample[sample_count]`（按 `seq` 升序）。

```c
#define IVP_PERF_MAGIC    0x46505649u  /* 'IVPF' */
#define IVP_PERF_VERSION  1u
#define IVP_PERF_NAME_MAX 32
#define IVP_MAX_PERF_RECORDS 32

enum
{
    IVP_PERF_FLAG_TRUNCATED  = 0x1,  /* 样本超出容量被截断 */
    IVP_PERF_FLAG_GPU_TIMING = 0x2   /* 插件确实采到了 GPU 时间 */
};

typedef struct IvpPerfHeader
{
    uint32_t magic;
    uint32_t version;       /* IVP_PERF_VERSION */
    uint32_t struct_size;   /* sizeof(IvpPerfHeader) */
    uint32_t record_size;   /* sizeof(IvpPerfRecord)，前向兼容用 */
    uint32_t record_count;
    uint32_t sample_size;   /* sizeof(IvpPerfSample) */
    uint32_t sample_count;
    uint32_t flags;         /* IVP_PERF_FLAG_* */
    uint64_t uptime_us;     /* 插件实例创建至今 */
    uint64_t total_calls;
    uint64_t dropped_samples;
    uint32_t capabilities;  /* 预留：插件支持的高级采样能力 */
    uint32_t reserved;
} IvpPerfHeader;            /* 64 B */

typedef struct IvpPerfRecord   /* 每个 opcode 一条聚合 */
{
    uint32_t struct_size;
    uint32_t opcode;
    uint64_t count;         /* 完成次数，含失败 */
    uint64_t failures;
    double   last_us;
    double   min_us;
    double   max_us;
    double   total_us;
    double   gpu_last_us;   /* 0 = 该 op 或该平台无 GPU 计时 */
    double   gpu_total_us;
    char     name[IVP_PERF_NAME_MAX];  /* "scale"、"sdr2hdr"…，未知为空 */
} IvpPerfRecord;            /* 104 B */

typedef struct IvpPerfSample   /* 逐条样本，环形保留最近 512 条 */
{
    uint32_t struct_size;
    uint32_t opcode;
    uint64_t seq;           /* 自创建单调递增，宿主用来判重 */
    uint64_t start_us;      /* 插件 steady_clock，只用于算耗时 */
    uint64_t duration_us;
    uint64_t gpu_us;        /* 0 = 未知 */
} IvpPerfSample;            /* 40 B */
```

`record_size` / `sample_size` 是前向兼容的关键：高版本插件追加字段时，旧宿主按自己知道的前缀解析，多余字节跳过。`avg_us` 不单独存（`total_us / count`），避免两份数据打架。

容量预算：头部 64 B + 9～10 条聚合约 1 KB + 512 条样本 20 KB。宿主默认给 **64 KiB**，插件超出时按记录边界截断并置 `IVP_PERF_FLAG_TRUNCATED`。

### 插件侧实现

改动在 `imagegl-plugin` 仓库，本仓只做宿主接入。

```cpp
// src/perf_registry.h
namespace ImageGL
{
    class PerfRegistry
    {
    public:
        void Record(uint32_t opcode, double us, double gpuUs, bool ok);
        size_t Serialize(void* dst, size_t capacity,
            const IvpQueryPerfConfig& config);   // 返回实际字节数
    private:
        struct OpStat { uint64_t count, failures;
                        double lastUs, minUs, maxUs, totalUs,
                               gpuLastUs, gpuTotalUs; };
        std::mutex mutex_;
        std::array<OpStat, IVP_MAX_PERF_RECORDS> stats_{};
        std::deque<IvpPerfSample> samples_;      // 上限 512，溢出丢最旧
        uint64_t seq_ = 0;
        uint64_t dropped_ = 0;
        std::chrono::steady_clock::time_point epoch_ =
            std::chrono::steady_clock::now();
    };
}
```

`invoke` 包装只做三件事：

```cpp
IvpStatus Api::Invoke(void* instance, const IvpInvokeRequest* request,
                      IvpInvokeResponse* response)
{
    if (request->opcode == IVP_OP_QUERY_PERF)      // 查询自身不计时
        return QueryPerf(instance, request, response);

    const auto begin = std::chrono::steady_clock::now();
    IvpStatus status = Dispatch(instance, request, response);
    const double us = std::chrono::duration<double, std::micro>(
        std::chrono::steady_clock::now() - begin).count();
    perf_.Record(request->opcode, us, LastGpuUs(), status == IVP_STATUS_OK);
    return status;
}
```

- 两次 `steady_clock::now()` 加一次短锁，相对单次几十毫秒的 GPU 算子可忽略。
- **失败也记**：`failures` 是排障第一现场（显存不足、着色器编译失败、参数非法）。
- `gpu_us` 来自 GL timer query；不支持计时查询的平台返回 0 且不置 `IVP_PERF_FLAG_GPU_TIMING`，宿主据此隐藏 GPU 列，而不是显示一列 0。
- 查询分支：校验 `config.kind/size`，在缓冲区里找第一个 `IVP_ROLE_OUTPUT`，`Serialize` 后把 `out->desc.size` 改成实际字节数；`IVP_PERF_QUERY_RESET` 清零计数与样本，但保留 `uptime_us` 与 `seq` 的单调性（`seq` 回退会让宿主时间线错乱）。

### 沙箱与宿主运行时

**`ivplugin-host` 零改动**。它已经把 `opcode + config blob + buffers` 原样转成 `IvpInvokeRequest`，并且 `buffer_count` 没有"必须为 2"的假设；`IVP_FORMAT_BYTES` 只是描述符字段，沙箱不解释格式；输出被标记 `OMIT_DATA` 时沙箱在本地按容量分配、回传实际字节。`ivp_host_invoke` 也无需改动：查询就是一次普通 invoke，共用 `invokeMutex`、超时、取消与退役逻辑。

实现阶段只需验证两点（加测试，不改代码）：

1. 单 buffer、64 KiB、`format = IVP_FORMAT_BYTES` 的 INVOKE 能完整往返；
2. 插件写回 `desc.size < 容量` 时，宿主拿到的字节数与 `desc.size` 一致，不出现补零块。

### 客户端 API

```cpp
struct PerfQueryOptions
{
    bool reset = false;
    bool includeSamples = true;
    uint32_t opcodeFilter = 0;   // 0 = 全部
    uint32_t maxSamples = 0;     // 0 = 只要聚合
    size_t capacityBytes = 64 * 1024;
};

struct PluginPerfOp
{
    uint32_t opcode = 0;
    std::string name;
    uint64_t count = 0, failures = 0;
    double lastUs = 0, minUs = 0, maxUs = 0, totalUs = 0;
    double gpuLastUs = 0, gpuTotalUs = 0;
    double AverageUs() const { return count ? totalUs / count : 0.0; }
};

struct PluginPerfSample
{
    uint32_t opcode = 0;
    uint64_t seq = 0, startUs = 0, durationUs = 0, gpuUs = 0;
};

struct PluginPerfSnapshot
{
    int64_t hostRecvMs = 0;      // 宿主收到快照的时刻，铺时间线用
    uint64_t uptimeUs = 0, totalCalls = 0, droppedSamples = 0;
    bool truncated = false;
    bool gpuTiming = false;
    std::vector<PluginPerfOp> ops;
    std::vector<PluginPerfSample> samples;
};

bool QueryPerf(const PerfQueryOptions& options, PluginPerfSnapshot& out,
    std::string& error, const std::string& pluginId = std::string());
```

实现要点：

1. **先查能力位**再发请求；老插件直接返回 `false` + `"plugin does not report performance"`，不浪费一次往返。
2. 查询固定发往该插件已选定的宿主，不参与 `priority` / `op.<name>` 调度。
3. 现有 `InvokeOp` 写死 `buffer_count = 2`，需要补一个 `InvokeSingleOutput(...)`。
4. 解析放在 `ivplugin-client/include/plugin_perf.h` 的纯函数里，便于单测：

```cpp
bool IvpParsePerfSnapshot(const void* data, size_t bytes,
    PluginPerfSnapshot& out, std::string* error);
```

校验顺序：`bytes >= sizeof(header)` → `magic` → `version` → `record_size >= sizeof(IvpPerfRecord)` → `record_count <= IVP_MAX_PERF_RECORDS` → 各区段按 `record_size/sample_size` 步进且不越界。任何一步失败都返回 `false`，不部分采用。

5. 客户端按 `pluginId` 缓存最近一次成功快照（`mutex + map`），UI 无锁读取；查询失败保留旧值并附 `LastError()`，面板不闪空。

### 应用侧接入

不新增窗口，在现有统计窗口（`PerfStat` 表格 + `Export to File` 追踪开关）里加一段：

```text
Plugin: imageviewer.gpu 1.2.0 (pid 21384)        [Reset] [Refresh]
op              count   avg(ms)  min(ms)  max(ms)  gpu(ms)  fail
scale              12    487.3    462.1    538.9    451.0     0
sdr2hdr             3    118.7    112.4    130.2      —       0
timeline (last 120 samples)  ▁▂▅▇▅▃▂▁▁▂▄▆▇▅▃ ...
```

- 数据来自 1 Hz 轮询线程写入的缓存；UI 只做快照拷贝 + `ImGui::PlotLines`，任何情况下不阻塞。
- 没有 `IVP_CAP_QUERY_PERF` 时显示"该插件不上报性能"，不给 Reset 按钮。
- `gpuTiming == false` 时该列显示 `—`，不伪造。
- Reset 走 `PerfQueryOptions{ .reset = true }`；`Refresh` 只置 flag，下一次轮询取数。
- 轮询线程先 `Join` 再走既有的 `Shutdown()` 顺序。

文案按既有规则走 `_T()`，同步在 `ImageViewApp/res/i18n_zh_CN.lang` 增加：

```ini
Plugin performance=插件性能
Reset=重置
This plugin does not report performance=该插件不上报性能
```

### 线程、时序与开销

```text
UI 线程           轮询线程(1 Hz)              沙箱              插件
  │ 读缓存            │                          │                 │
  │                  │ QueryPerf → INVOKE ─────▶│ invoke ────────▶│ Serialize(snapshot)
  │                  │◀──── RESULT (≈20 KB) ────│◀────────────────│
  │                  │ 解析 + 写缓存             │                 │
```

- 查询与业务调用共用 `invokeMutex`，天然串行。20 KB 往返在微秒到毫秒级，但若正赶上一次 2 秒的 8K 超分就会排队——只有轮询线程在等，UI 不受影响。
- 插件时间只用于算耗时差值；时间线横轴用宿主 `hostRecvMs` 递减铺开，不混用两套时钟。
- 稳态开销：插件侧每次调用约 50 ns 计时 + 一次短锁；查询本身 1 Hz、20 KB。

### 兼容性

| 组合 | 行为 |
|------|------|
| 新宿主 + 老插件（`0x1ff`） | `hasPerfQuery == false`，面板提示不上报，不发请求 |
| 新宿主 + 新插件 | 正常查询 |
| 老宿主 + 新插件 | 老宿主不认识该 opcode，多一个能力位无影响 |
| 新宿主 + 未来插件（`record_size` 更大） | 按 `record_size` 步进，只解析已知前缀，多余字段忽略 |
| 快照被截断 | `IVP_PERF_FLAG_TRUNCATED` → `truncated = true`，面板提示样本可能不完整 |

版本策略：协议版本不变（没有新帧、没有改布局）；插件 ABI 不变（opcode 与 config kind 是追加的枚举值，`IvpPluginApi` 一个字节没动）；`image-plugin-sdk` 升 `1.2.0`，`ImageViewApp/plugins/image-plugin-sdk` 子模块指针随之上移；`plugins.conf` 的 `op.<name>` 增加可选 `query_perf`（只影响调度键解析）。

### 错误与健壮性

| 场景 | 处理 |
|------|------|
| 插件不识别 opcode | 返回 `IVP_STATUS_UNSUPPORTED`，客户端转成 `"plugin does not support perf query"` |
| 容量不足 | 按记录边界截断，置 `TRUNCATED`，仍然 `OK` |
| `magic/version` 不匹配 | 解析失败，丢弃整块，保留上次缓存 |
| `record_count` 超上限 / 段越界 | 视为协议错误，整体拒绝，不部分采用 |
| 查询超时 / 沙箱退出 | 沿用既有退役逻辑，下次调用重新 spawn；面板显示错误并清缓存 |
| Reset 与业务调用并发 | 同一个 `invokeMutex`，天然串行 |

快照只含计数与耗时，不含路径、像素或用户名；`name` 由插件写定长 ASCII。

### 测试计划

- SDK：`static_assert` 覆盖 `IvpQueryPerfConfig(16)`、`IvpPerfHeader(64)`、`IvpPerfRecord(104)`、`IvpPerfSample(40)`；`IVP_CAP_QUERY_PERF == 1u << 9`。
- `ivplugin-client`：新增 `tests/perf_snapshot_test.cpp`——正常解析、`record_size` 大于已知结构（前向兼容）、截断、魔数错误、`record_count` 越界、段越界全部返回 `false`；`client_smoke.cpp` 增加"无插件时 `QueryPerf` 干净失败"。
- `ivplugin-host`：`bench/ivplugin_bench.cpp` 增加 `--perf`，迭代结束后打印一次快照（顺带验证单输出缓冲 + 64 KiB 容量 + `OMIT_DATA` 往返）。
- `imagegl-plugin`：无 GL 上下文的单测覆盖 `PerfRegistry::Record/Serialize` 的计数、min/max、环形溢出、Reset 语义。
- ImageViewer：手动跑一次 1080p→4K 超分，确认 `scale` 计数递增、avg 与 `ivplugin-bench` 同量级；`gpuTiming` 为真时 GPU 列有值；插件缺失时显示不上报。
- 已完成的一次联调（Linux，`imagegl_plugin` 之外用一个只答 `IVP_OP_QUERY_PERF` 的桩插件）：`ivplugin-host` 沙箱原样编译，单输出缓冲声明 64 KiB / `IVP_FORMAT_BYTES`，插件返回 248 字节，RESULT 里 `desc.size = 248` 且不越界；`ImagePluginClient::QueryPerf` 解析出的 `ops[0].count=2`、`samples[0].durationUs=10`、`samples[1].durationUs=30` 与桩写入一致，`hasPerfQuery` 为真、`CachedPerf` 命中。这条链路同时验证了沙箱对未知 `IVP_FORMAT_*` 不做白名单校验（`ivplugin-host` 零改动成立）。

### 实施拆分与文件清单

**P0 — 契约、插件、宿主三端打通**

| 仓库 | 文件 | 内容 |
|------|------|------|
| `image-plugin-sdk` | `include/imageplugin/types.h` | `IVP_OP_QUERY_PERF`、`IVP_CAP_QUERY_PERF`、`IVP_FORMAT_BYTES` |
| | `include/imageplugin/configs.h` | `IvpQueryPerfConfig`、`IVP_CONFIG_QUERY_PERF`、`IVP_PERF_QUERY_*` |
| | `include/imageplugin/perf.h` | 新增头：`IvpPerfHeader/Record/Sample`、`IVP_PERF_MAGIC/VERSION/FLAG_*`、静态断言 |
| | `CMakeLists.txt` | 版本 `1.2.0` |
| | `docs/plugin-contract-design.md` | opcode 表加一行，补"查询类 opcode"小节 |
| `imagegl-plugin` | `src/perf_registry.h/.cpp` | 新增：聚合 + 样本环 + `Serialize` |
| | `ivPluginGetApiV1` 所在实现文件 | `invoke` 包装计时、`IVP_OP_QUERY_PERF` 分支、capabilities 置位 |
| | GL 后端实现文件 | 可选：GL timer query 汇总为 `gpu_us` |
| | `tests/perf_registry_test.cpp` | 新增 |
| `ivplugin-client` | `include/plugin_perf.h` | 新增：blob 解析 + `PluginPerfSnapshot` |
| | `include/imageplugin_client.h` | `PerfQueryOptions`、`QueryPerf()`、`PluginInfo::hasPerfQuery` |
| | `src/imageplugin_client.cpp` | `QueryPerf` 实现、`InvokeSingleOutput`、快照缓存 |
| | `src/plugin_manifest.cpp` | `ParseOpcodeName` 支持 `query_perf` |
| | `tests/perf_snapshot_test.cpp` | 新增 |
| `ImageViewer` | `ImageViewApp/plugins/image-plugin-sdk` | 子模块指针 → `sdk-v1.5.0` |
| | `ImageViewApp/app/app.cpp` | 统计窗口"插件性能"段、1 Hz 轮询线程、Reset |
| | `ImageViewApp/res/i18n_zh_CN.lang` | 三条文案 |
| | `doc/imageviewer-plugin-design.md` | 本章 + 契约/限制/文件索引更新 |

**P1 — 体验与诊断**

- 统计窗口时间线按 opcode 分色（`ImGui::PlotLines`）。
- 插件内部分段计时（上传 / 计算 / 回读）：`IvpPerfRecord` 追加 `stage_*` 字段，`record_size` 变大，老宿主自然忽略。
- `ivplugin-bench --perf` 输出表格化对比。
- 直方图与 p95：`perf.h` 增加 `IvpPerfBucket` 区段，`version` 升 2。

---

## 图像 AI（Operation > AI）

AI 能力由独立仓库 `imageai-plugin` 提供，通过 SDK 1.5.0 的 AI opcode 接入，**不进
`ImageViewLib`、不进 App 二进制**，也不并入 `imagegl-plugin`：推理需要的运行时与权重体积
和 GPU 算子完全不同，发布节奏也不同（插件仓库自己出包，App 绿色包不带插件与权重）。

### 契约侧（SDK 1.5.0）

| 项 | 值 |
|---|---|
| opcode | `IVP_OP_AI_SUPERRES` 11、`AI_RESTORE` 12、`AI_DENOISE` 13、`AI_MATTING` 14、`AI_INPAINT` 15、`AI_SEGMENT` 16、`AI_CAPTION` 17、`IVP_OP_QUERY_MODELS` 18 |
| config | `IvpAiConfig`(100 B)：model_id、scale、tile_size、overlap、backend、precision、max_vram_mb、flags |
| 清单 | `IvpAiModelHeader`(48 B) + `IvpAiModelInfo`(440 B)，最多 `IVP_AI_MAX_MODELS`(32) 条 |
| 能力位 | `IVP_CAP_BIT(op)`；`IVP_CAP_QUERY_MODELS` 用于选插件回答清单 |

`ai.h` 的清单按 `header.record_size` 步进解析，记录长大时老宿主仍能读它认识的部分。

### 分工：宿主分块，插件只管一块

- **宿主（`app/ai_job.cpp`）**：决定块网格与重叠、从源图取**真实邻域像素**当 halo、逐块调用、
  只把内部区域贴回目标图、进度与取消、格式转换与写盘。取消就是不再发下一块，协议无需新增。
- **插件**：收到一块（已含 halo）后直接推理，返回同尺寸 × scale 的结果。
  `overlap = -1` 表示"halo 已由调用方提供，不要再 padding"；`0` 用模型建议值；`>0` 用该值
  （仍夹到 `min(w,h)/2` 以内）。插件自己 padding 时用边缘复制，因此宿主一旦给了真实 halo，
  再让插件 padding 只会多一次无用放大。
- 因此插件永远不知道图像有多大、第几块、邻居是谁，也不需要知道宿主的内存布局。

### 宿主接入点

| 文件 | 内容 |
|---|---|
| `plugins/ivplugin-client/include/imageplugin_client.h` | `AiParams`、`AiModelInfo`、`AiSuperres`/`AiDenoise`/`QueryAiModels` |
| `plugins/ivplugin-client/src/imageplugin_client.cpp` | `FillAiConfig`（`tile_size` 固定 0）、`InvokeAiTile`、清单 blob 解析；`SelectHostForQuery` 由 `SelectHostForPerf` 抽出，错误文案不变 |
| `plugins/ivplugin-client/src/plugin_manifest.cpp` | `op.<name>` 名称表增加 `ai_superres`/`ai_denoise`/… 与 `query_models` |
| `app/ai_job.h` / `ai_job.cpp` | `AiJob`（每图 worker）+ `AiModelCatalog`（后台线程取清单，UI 不阻塞沙箱往返） |
| `app/ai_window.h` / `ai_window.cpp` | Operation > AI 面板：算子、模型、倍率、块尺寸/重叠（实时块数）、后端、格式与目录 |
| `app/image_loader.h` | `ImageContext` 的 AI 字段与 `AiModelCatalog` |
| `app/image_window.cpp` | `Operation > AI` 子菜单、面板渲染、job 轮询收尾 toast |
| `res/i18n_zh_CN.lang` | AI 相关中文文案 |

门控与其它插件操作一致：`Available() && HasOp(IVP_OP_AI_*)` 为假则菜单项置灰，并把
`LastError()` 与安装提示直接写在菜单/面板上，避免"点了没反应"。AI 无 CPU 回退实现，
因此失败即 job 失败，不静默降级。

### 运行时前提

1. `plugins/plugins.conf` 里登记插件（`op.ai_superres=30` 按名或 `op.11=30` 按号）。
2. `<app>/plugins/imageai/` 内要有 `imageai_plugin.dll` 与 `onnxruntime.dll`（插件从**模块目录**
   加载运行时，沙箱工作目录不可信）。
3. `models/models.conf` 与权重同目录；清单决定 `Operation > AI` 里能选到哪些模型。

### 限制（P0）

- 只接受 8 位源图；16 位/HDR 直接报错，不静默降位深。
- 后端只有 ONNX Runtime CPU EP；DirectML / Core ML / Vulkan 在契约里占位，显式回
  `IVP_STATUS_UNSUPPORTED`。
- 批量 AI 模式尚未实现。

### 参数默认值与执行边界（P0 收口）

P0 第一轮把链路跑通，这一轮把默认值与边界收紧：

| 项 | 变化 |
|---|---|
| 块尺寸 / 重叠 | 默认改为"跟随模型"：`tileSize = 0`、`overlap = -1`；`AiJob` 在需要时查一次 `IVP_OP_QUERY_MODELS`，用 `IvpAiModelInfo.tileSize/overlap` 作为生效值，兜底 `kDefaultAiTileSize`(256)。面板显示生效值与块数，而不是让人对着 256/16 猜 |
| 取消 | 面板的 Cancel 除了让 job 停发下一块，还会 `ImagePluginClient::CancelCurrent()` 打断在飞的那一块；job 把这类失败按 `JOB_STATUS_CANCELLED` 收尾，不报成推理失败 |
| 显存预算 | 面板新增 Max VRAM（0 = 插件自管）；`IvpAiConfig.max_vram_mb` 由插件落实为"权重会话个数上限"，权重本身放不下时回 `IVP_STATUS_OUT_OF_MEMORY` 并给出可读原因 |
| 精度 | 面板新增 Precision；FP16 置灰，只有 GPU 后端编译进插件后才可选，避免"选了再报 UNSUPPORTED" |
| 耗时 | job 记录块数/平均每块毫秒/总耗时（`AiJob::SnapshotTiming()`），面板显示；插件侧的 `QueryPerf` 面板本来就按 op 名遍历（`ai.superres` 等），无需改动 |

后续若要把"每块耗时"用于自适应（超时降块、按显存挑块），应从 `AiTiming` 与
`IvpAiModelInfo.vramBytes` 两条数据出发，不要在面板里另算一份。

---

## 诊断工具 ivplugin-bench

```bash
cd build-x64/ImageViewApp/Release
./ivplugin-bench.exe --iters 6                 # 默认 1920x1080 → 4K
./ivplugin-bench.exe --iters 4 --arena         # 两端缓冲放 arena（零拷贝）
./ivplugin-bench.exe --client --iters 5        # 走 ImagePluginClient（app 真实路径）
./ivplugin-bench.exe --w 3840 --h 2160 --scale 2 --iters 2
IMAGEVIEWER_PLUGIN_ARENA_MB=-1 ./ivplugin-bench.exe --iters 3   # 强制流式
```

PowerShell 里设置环境变量用 `$env:IMAGEVIEWER_PLUGIN_ARENA_MB = "-1"`，跑完 `Remove-Item Env:\IMAGEVIEWER_PLUGIN_ARENA_MB` 还原。

| 参数 | 说明 |
|------|------|
| `--plugin` / `--sandbox` | 覆盖默认路径（默认从 exe 目录解析） |
| `--w` / `--h` | 源尺寸 |
| `--scale` | 2 或 4 |
| `--iters` | 轮数（第 0 轮含着色器编译与上下文创建，看第 1 轮起的稳态） |
| `--preset` | `hq-a` … `fast-d` |
| `--timeout` | 单次调用超时，用来验证超时路径 |
| `--arena` | 输入/输出都从 arena 分配 |
| `--client` | 走公共 client API，并用 arena 平面 |

工具会打印插件信息、沙箱 pid、每轮耗时与采样校验和，最后一行说明本次实际走的传输路径（`zero copy` / `host stages pixels` / `streaming fallback`）。

---

## 扩展指引

### 新增一个算子（例如批量去噪接插件）

1. `configs.h` 里确认已有 `IVP_CONFIG_*` 与 opcode；没有则走 vendor 段（`IVP_OP_VENDOR_BASE`）。
2. 插件侧在 `PluginInvoke` 的 `switch` 里加分支，实现 `InvokeXxx`（参考 `InvokeScale`：读 config → 配置 ImageGL → 检查 available → 调用 → 映射错误码）。
3. client 加一个薄封装（照 `Scale` 的样子填 `IvpHostBuffer`，`FillRgbaBuffer` 支持 RGBA8）。
4. UI/作业侧用 `HasOp(IVP_OP_XXX)` 决定菜单可用性，并用 `AllocatePluginTarget` 申请目标平面以吃到零拷贝。
5. `ivplugin-bench` 加对应 opcode 的压测分支（或直接复用 `--client`）。

### 换一个插件实现

只要导出一个符合 `plugin.h` 的 `ivPluginGetApiV1`，沙箱与宿主一行不用改。注意：

- 不要跨边界持有宿主内存；不要抛异常；
- 所有结构体只追加字段，破坏性修改必须升 `IVP_PLUGIN_ABI_VERSION`；
- 只使用 `IVP_FORMAT_*`，不要依赖 ImageViewLib 的 `Format::ImgFormat` 数值；
- 需要新协议位时，先扩 SDK 的 `include/imageplugin/wire_ext.h`（发新 SDK tag）并在 HELLO_ACK 里协商，**不要**改 `process.h` 或 bump 协议版本。

---

## 兼容性与版本策略

| 版本 | 位置 | 破坏性变更时 |
|------|------|--------------|
| 线协议 `IVP_PROTOCOL_VERSION` | `types.h` | 升版本，HELLO 阶段拒绝 |
| 插件 ABI `IVP_PLUGIN_ABI_VERSION` | `types.h` | 升版本，`ivPluginGetApiV1` 参数不匹配即返回 NULL |
| 协议扩展位 | `include/imageplugin/wire_ext.h`（SDK） | 只加位，全部经 HELLO_ACK 协商 |

SDK 发布版本（`project(ImagePluginSdk VERSION)`）为 **1.1.0**：线协议与插件 ABI 仍是 v1，1.1.0 只是把扩展位收进契约（`wire_ext.h`），布局与协商规则不变，1.0.0 的二进制仍可互通。插件只导出 `ivPluginGetApiV1`。0.x 时代的 in-process 表（`abi.h` / `ivPluginGetApi`）已删除——沙箱从未实现过它，因此不再作为兼容路径对外承诺；导出符号缺失会在加载阶段报具名错误，而不是静默降级。

兼容矩阵：

| host | sandbox | 行为 | 验证 |
|------|---------|------|------|
| 新 | 新 | 流式 + arena（若平台支持） | 实测 |
| 新 | 旧 | 旧沙箱不回 `STREAM_OUTPUTS` → 退回整帧布局（可用，慢约 20%） | 实测 |
| 新 | 新但 arena 失败 | `arenaReady=false` → 流式 | 实测（`IMAGEVIEWER_PLUGIN_ARENA_MB=-1`） |
| 旧 | 新 | 新沙箱多回的标志位被旧 host 忽略 | 按协议推导 |

设计原则：**任何一个新特性都必须能被"对端不支持"降级掉**，且降级路径的像素结果必须与最优路径完全一致。

---

## 已知限制与后续方向

- **插件性能只覆盖插件内部**：查询快照反映插件自报的 invoke 耗时与可选 GPU 计时，不含管道搬运与 arena 拷贝；宿主侧要看自己的往返成本，仍用 `PerfStat` 记 `plugin.roundtrip`，两者并排展示，互不冒充。
- **性能查询与业务调用串行**：共用 `invokeMutex`，一次 8K 超分期间面板最多晚两秒刷新；要让查询插队得改沙箱与插件的线程模型，收益有限。
- **GPU 计时依赖平台 timer query**：不支持时该列显示 `—`，不能用 CPU 墙钟冒充。
- **样本环固定 512**：连拍场景会丢弃，`dropped_samples` 如实上报；后续可按 opcode 分环。
- **GPU 纹理仍要上传/回读**：真正的端到端零拷贝需要跨进程共享 D3D11 texture + `WGL_NV_DX_interop2`（Windows）或 dmabuf + EGL（Linux），与驱动强相关，属于后续阶段；当前方案止步于"系统内存零拷贝"。
- **Linux 没有共享内存**：POSIX 分支只有流式路径，未实现 `shm_open` + `mmap` 版本。
- **取消不能打断在飞的 GL 调用**：见"取消的真实语义"，需要沙箱改成"工作线程跑 invoke、主线程读帧"。
- **单实例、串行**：app 只用一个 host，批量作业排队执行；多实例并行需要每个实例一个进程（可做，但显存与启动成本要一起算）。
- **arena 只增不减**：bump 分配器靠"租约归零"整体回卷（临时区每次调用都会回卷，长期不还的是应用持有的持久区）。若某个 `Mat` 长期持有（例如作业结果一直留在界面上），水位会持续上涨，最终退回堆分配——安全但有性能抖动。详见[图像内存管理](#图像内存管理)。
- **`IVP_BUFFER_FLAG_QUERY_SIZE` 仍未实现**：目前输出容量由 app 自己算（`AllocatePluginTarget` 的 w×h×4），SDK 里的"先问大小"路径没有接。
- **插件侧硬编码 RGBA8**：`Anime4KPipeline` 与中间缓冲按 `w*h*4` 处理，源图必须转 RGBA8；想省掉这次转换要改插件仓库。

---

## 相关文件索引

| 关注点 | 文件 |
|--------|------|
| 协议/ABI/配置定义 | `ImageViewApp/plugins/image-plugin-sdk/include/imageplugin/{types,process,plugin,host,configs}.h`（子模块） |
| 协议扩展位 | `ImageViewApp/plugins/image-plugin-sdk/include/imageplugin/wire_ext.h`（子模块） |
| 性能快照契约 | `ImageViewApp/plugins/image-plugin-sdk/include/imageplugin/perf.h`（子模块，随 SDK 1.2.0 引入） |
| 宿主运行库 | `ImageViewApp/plugins/ivplugin-client/src/imageplugin_host.cpp`（子模块） |
| app 高层封装 | `ImageViewApp/plugins/ivplugin-client/include/imageplugin_client.h`、`src/imageplugin_client.cpp`（子模块） |
| 沙箱 | `ImageViewApp/plugins/ivplugin-host/sandbox/ivplugin_host.cpp`（子模块） |
| 基准工具 | `ImageViewApp/plugins/ivplugin-host/bench/ivplugin_bench.cpp`（子模块） |
| 构建与打包 | `ImageViewApp/CMakeLists.txt`、`cmake/package.cmake` |
| app 接入 | `ImageViewApp/app/{superres_job,restore_job}.cpp`、`ImageViewApp/app/image_job.{h,cpp}`、`ImageViewApp/app/app.cpp` |
| 插件实现（独立仓库） | `imagegl-plugin/src/imagegl_plugin_entry.cpp` |
| 参考实现文档 | [ImageViewLib 公开 API](imageviewlib-api.md)、[编译指南](build-guide.md) |
