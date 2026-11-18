# ImageViewer 开发者激活流程

> - 适用版本：1.0.0
> - 读者：负责构建、签发和部署 Pro 许可证的开发/运维人员
> - 涉及组件：ImageViewApp、ImageViewUtils、ImageViewLib
> - 最后更新：2026 年 11 月 15 日

本文说明 ImageViewer 的离线激活机制、许可证格式、签发工具构建与使用、部署和验证方法。面向了解源码和构建流程的开发人员；最终用户的激活操作见 [基础版/专业版与离线授权说明](edition-guide.md)。

> 内部文档：不随最终用户文档包发布。

> 安全要求：`ImageViewLicenseTool` 具备签发能力，**不得交给最终用户，也不得放入面向最终用户的便携包或安装包**。构建配置已将它排除在便携包之外，源码只在受控仓库中维护。只应在受控的构建机或授权管理人员的机器上使用。

---

## 目录

- [1. 适用范围与安全要求](#1-适用范围与安全要求)
- [2. 激活机制概览](#2-激活机制概览)
- [3. 代码结构与调用链](#3-代码结构与调用链)
- [4. 许可证格式](#4-许可证格式)
- [5. Machine ID 生成规则](#5-machine-id-生成规则)
- [6. 构建签发工具](#6-构建签发工具)
- [7. 生成激活码](#7-生成激活码)
- [8. 保存为 license.lic](#8-保存为-licenselic)
- [9. 部署与加载](#9-部署与加载)
- [10. 验证](#10-验证)
- [11. 错误与排查](#11-错误与排查)
- [12. 安全与运维](#12-安全与运维)
- [13. 端到端 Runbook](#13-端到端-runbook)
- [14. 相关文档](#14-相关文档)

---

## 1. 适用范围与安全要求

ImageViewer 使用单一程序包，通过离线激活码在运行时切换基础版（Basic）和专业版（Pro）。激活码由 `ImageViewLicenseTool` 在厂商侧生成，App 与命令行工具使用相同的许可证格式和默认文件名。

必须遵守的约束：

- 签发工具只在内部构建，不随发行包分发。
- 激活码、Machine ID 和 `license.lic` 不提交到公开仓库，不粘贴到工单、聊天群或截图中。
- 许可证采用对称 HMAC 校验，内置密钥可从二进制中提取；它是篡改检测和授权管理手段，不是强 DRM。密钥一旦泄露，需要更换密钥并重新构建签发工具和所有相关程序。
- 许可证只在本地校验，不联网，也不上传任何信息。

---

## 2. 激活机制概览

```text
客户机器                       厂商/开发侧
─────────                     ─────────────
启动 App / CLI
  └─ Edition::Initialize()
       └─ 读取 license.lic
            ├─ 无文件/无效 → Basic
            └─ 验签通过 → Pro

需要 Pro 授权时：
获取 Machine ID ────────────→ ImageViewLicenseTool
                               └─ 生成 IV1 激活码
                                    └─ 保存为 license.lic
                                         └─ 部署回目标机器
                                              └─ 重启后生效
```

核心行为：

- App 启动时调用 `Edition::Initialize()`，读取许可证文件并确定当前版本；无有效许可证时以基础版运行。
- 命令行工具启动时调用 `EditionCli::Initialize()`，内部执行 `Edition::Initialize()` 并调用 `ImageGL::SetGpuEnabled(Edition::IsPro())`。
- GUI 激活窗口调用 `Edition::Activate(code)`，验签成功后写入 `license.lic`，并在当前进程内立即切换为 Pro。
- 基础版运行 CLI 时传入 `--hw` 不会报错退出，而是打印 `GPU acceleration requires the Pro edition; falling back to CPU.` 并回退 CPU。
- 整个流程不需要网络连接。

版本与功能门控：

| 功能 | 枚举值 | 基础版 | 专业版 |
|------|--------|:------:|:------:|
| GPU 加速 | `Edition::Feature::Gpu` | 否 | 是 |
| 批量处理 | `Edition::Feature::Batch` | 是（CPU） | 是 |
| 图像加速 | `Edition::Feature::ImageAccelerate` | 否 | 是 |

`HasFeature()` 对 `Feature::Batch` 在基础版和专业版都返回 `true`；`Feature::Gpu` 和 `Feature::ImageAccelerate` 只在专业版返回 `true`。基础版批量处理只使用 CPU。许可证 payload 里的 `features` 字段只用于记录，**不参与功能判断**。

---

## 3. 代码结构与调用链

| 文件 | 职责 |
|------|------|
| `ImageViewLib/license/edition.h` | 公开 API：`Initialize`、`Activate`、`ActivateFromFile`、`Get`、`GetLevel`、`IsPro`、`HasFeature`、`CurrentMachineId`、`LicensePath` |
| `ImageViewLib/license/edition.cpp` | 许可证解析、验签、过期/设备校验、文件读写；内置 `kLicenseKey` |
| `ImageViewLib/license/edition_internal.h` | 仅签发工具和单元测试使用的 `BuildPayload`、`SignCode`、`VerifyCode` |
| `ImageViewLib/license/machine_id.cpp` | 平台 Machine ID 读取与哈希截断 |
| `ImageViewLib/license/sha256.h` | SHA-256、HMAC-SHA256、Base64Url、常量时间比较 |
| `ImageViewUtils/licensetool/main.cpp` | `ImageViewLicenseTool` 命令行入口，构造 payload、签名并自校验 |
| `ImageViewUtils/common/edition_cli.cpp` | CLI 侧初始化版本并设置 GPU 开关 |
| `ImageViewApp/app/app.cpp` | GUI 启动初始化与 `Help > License / Activate Pro` 激活窗口 |

关键调用点：

- App 启动：`Edition::Initialize()` → `appContext.isPro = Edition::IsPro()`；Pro 时尝试创建无头 OpenGL 上下文。
- GUI 激活：`Edition::Activate(codeBuf)` 成功后会设置 `isPro`、启用 GPU，并尝试初始化无头上下文。
- CLI 启动：`EditionCli::Initialize()`；`formattrans`、`scale`、`rotate` 在 `--hw` 时检查 `EditionCli::IsPro()`。
- `imgproc` 也调用 `EditionCli::Initialize()`，但没有 `--hw` 参数，始终使用 CPU。

文件加载规则：

- `Edition::LicensePath()` 首先检查环境变量 `IV_LICENSE_PATH`（非空时生效）。
- 否则返回可执行文件所在目录下的 `license.lic`；无法解析可执行目录时回退为当前目录的 `license.lic`。
- `Initialize()` 与 `ActivateFromFile()` 只读取文件第一行；多余行会被忽略。
- `Activate()` 成功时把去掉首尾空白的激活码写入 `license.lic`。如果文件写入失败，当前进程仍会切换为 Pro，但重启后丢失。

---

## 4. 许可证格式

激活码是单行文本：

```text
IV1.<Base64Url(payload)>.<Base64Url(signature)>
```

- `payload` 是字段串，`signature` 是 `HMAC-SHA256(kLicenseKey, payload)`。
- 两段都使用 Base64Url 编码，不含 `=` 填充。
- 校验时先检查格式，再解码、按常量时间比较签名，最后解析 payload。

payload 的规范字段顺序：

```text
edition=pro;licensee=<授权对象>;issued=<签发日期>;expires=<到期日>;machine=<Machine ID>;features=gpu,batch,accelerate
```

| 字段 | 必填 | 说明 |
|------|------|------|
| `edition` | 是 | 必须为 `pro`；否则返回 `license is not a Pro edition` |
| `licensee` | 是 | 授权对象；写入前会把 `;`、`=`、`\r`、`\n` 替换为 `_` |
| `issued` | 是 | 签发日期，仅记录，不参与过期判断；默认 `2026-01-01` |
| `expires` | 是（可为空） | 到期日，空值表示永久；按 `YYYY-MM-DD` 字符串与本机当天日期比较 |
| `machine` | 是（可为空） | 绑定设备的 Machine ID，空值表示不绑定；与实际 Machine ID 区分大小写比较 |
| `features` | 否 | 当前固定写入 `gpu,batch,accelerate`，解析时忽略，不作为功能开关 |

> `licensee`、`issued`、`expires`、`machine` 写入 payload 前都会把 `;`、`=`、`\r`、`\n` 替换为 `_`，避免破坏字段结构。
校验顺序与失败原因：

1. 去除首尾空白后不能为空，否则 `license is empty`。
2. 必须以 `IV1` 开头且恰好两个 `.`，否则 `unsupported license format` 或 `malformed license code`。
3. 两段必须能 Base64Url 解码，否则 `license payload is not valid base64`。
4. 签名必须匹配，否则 `license signature is invalid`。
5. `edition` 必须为 `pro`，否则 `license is not a Pro edition`。
6. `expires` 非空且早于当天，返回 `license expired on YYYY-MM-DD`。
7. `machine` 非空且不等于 `CurrentMachineId()`，返回 `license is bound to a different machine`。

注意：

- `expires` 使用字符串比较，必须零填充为 `YYYY-MM-DD`；不要写 `2027-1-1`。
- 日期取本机本地时间，系统时钟被回拨可能延长有效期。
- 修改 payload 后签名必然失效，无法通过手工编辑许可证内容来延长授权。

---

## 5. Machine ID 生成规则

`Edition::CurrentMachineId()` 的输入来源：

| 平台 | 来源 |
|------|------|
| Windows | 注册表 `HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Cryptography` 的 `MachineGuid`（64 位视图） |
| Linux | `/etc/machine-id`，不存在时读取 `/var/lib/dbus/machine-id` |

处理方式：

1. 读取原始平台标识；读取失败时返回空字符串。
2. 计算 `SHA-256("ImageViewerMachine:" + seed)`。
3. 取十六进制摘要前 16 位小写字符作为 Machine ID。

结果形如 `0123456789abcdef`。原始平台标识不会写入许可证，也无法从 Machine ID 反推。

设备绑定注意事项：

- 重装操作系统、更换系统盘或修改 MachineGuid 可能导致 Machine ID 变化，需要重新签发。
- Machine ID 为空时，任何绑定设备的许可证都会校验失败。
- 签发时必须原样使用目标机器 GUI 中 `Copy Machine ID` 复制的内容，区分大小写。

---

## 6. 构建签发工具

先完成常规构建配置，再单独构建 `ImageViewLicenseTool` 目标：

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target ImageViewLicenseTool
```

生成位置：

```text
build/ImageViewUtils/Release/ImageViewLicenseTool.exe   # MSVC
build/ImageViewUtils/ImageViewLicenseTool                # MinGW / Linux
```

构建配置说明：

- 目标定义在 `ImageViewUtils/CMakeLists.txt`，链接 `ImageView` 静态库。
- 该目标不会被复制进便携包：`ImageViewApp/CMakeLists.txt` 的 `UTILS_EXES` 只包含 `formattrans`、`scale`、`rotate`、`imgproc`。
- 签发工具依赖 `edition_internal.h` 和内置密钥，构建机应限制访问权限。

---

## 7. 生成激活码

命令格式：

```text
ImageViewLicenseTool <licensee> [issued=YYYY-MM-DD] [expires=YYYY-MM-DD] [machine=<machine-id>]
```

| 参数 | 必填 | 说明 |
|------|------|------|
| `<licensee>` | 是 | 授权对象，可写公司名、项目名或用户名；含空格时用双引号包住 |
| `issued=YYYY-MM-DD` | 否 | 签发日期，仅记录在激活码中；默认 `2026-01-01`，建议填实际日期 |
| `expires=YYYY-MM-DD` | 否 | 到期日；省略表示永久授权；到期后程序回到基础版 |
| `machine=<machine-id>` | 否 | 绑定设备；省略表示不绑定；必须与目标机器显示的 Machine ID 完全一致 |

常用示例：

```powershell
# 永久、不绑定设备
.\ImageViewLicenseTool.exe "ACME Corp"

# 指定到期日
.\ImageViewLicenseTool.exe "ACME Corp" expires=2027-12-31

# 绑定设备并指定到期日
.\ImageViewLicenseTool.exe "ACME Corp" expires=2027-12-31 machine=0123456789abcdef

# 指定签发日期
.\ImageViewLicenseTool.exe "ACME Corp" issued=2026-11-14 expires=2027-12-31 machine=0123456789abcdef
```

工具行为：

- 激活码输出到 stdout，单独一行；不会自动写 `license.lic`。
- 未识别的参数或未知键会打印到 stderr，但不会写入激活码。
- 生成后会在内部调用 `VerifyCode` 自校验；自校验失败时返回 1，且不输出可用激活码。
- 缺少 `<licensee>` 时返回 1 并打印用法。
- `licensee`、`issued`、`expires`、`machine` 中的 `;`、`=`、`\r`、`\n` 会被替换为 `_`，避免破坏 payload 结构。

---

## 8. 保存为 license.lic

推荐保存为 **ASCII/UTF-8 无 BOM 的单行文本**，文件名使用 `license.lic`。不要使用 UTF-16、BOM 或前后说明文字。

Windows PowerShell：

```powershell
$code = & .\ImageViewLicenseTool.exe "ACME Corp" expires=2027-12-31 machine=0123456789abcdef
if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($code)) {
    throw "license generation failed"
}
$code | Set-Content -LiteralPath .\acme-2027.lic -Encoding ASCII
Get-Content .\acme-2027.lic
```

Linux/macOS：

```bash
./ImageViewLicenseTool "ACME Corp" expires=2027-12-31 machine=0123456789abcdef > acme-2027.lic
```

常见问题：

- 不要直接在 Windows PowerShell 5.1 中用 `>` 重定向到 `license.lic`，它可能写出 UTF-16LE，导致程序读取第一行时无法识别 `IV1`。
- 激活码必须完整保存在第一行；程序只读取第一行。
- 建议按客户/设备分别保存，例如 `acme-2027.lic`、`acme-pc01.lic`，并记录授权对象、Machine ID、签发日期和到期日。

---

## 9. 部署与加载

默认部署位置是可执行文件所在目录：

```text
ImageViewer/
├── ImageViewApp.exe
├── license.lic
├── formattrans.exe
└── ...
```

手动部署示例（以仓库构建目录为例，实际替换为安装目录）：

```powershell
Copy-Item -LiteralPath .\acme-2027.lic -Destination .\build\ImageViewApp\Release\license.lic
Copy-Item -LiteralPath .\acme-2027.lic -Destination .\build\ImageViewUtils\Release\license.lic
```

App 与命令行工具不在同一目录时，可以用 `IV_LICENSE_PATH` 指向同一份许可证：

```powershell
$env:IV_LICENSE_PATH = 'D:\ImageViewer\license.lic'
```

```bash
export IV_LICENSE_PATH=/opt/imageviewer/license.lic
```

部署方式对比：

| 方式 | 操作 | 适用场景 |
|------|------|----------|
| 手动放置 | 把 `license.lic` 放到可执行文件目录 | 单机、绿色包、离线交付 |
| GUI 激活 | 打开 `Help > License / Activate Pro`，粘贴激活码并点击 `Activate` | 客户现场已有激活码 |
| 环境变量 | 设置 `IV_LICENSE_PATH` 指向共享许可证 | App 与 CLI 分目录、集中管理 |
| 代码调用 | `Edition::ActivateFromFile(path)` 或 `Edition::Activate(code)` | 集成到安装脚本或自定义启动器 |

注意：

- `Edition::ActivateFromFile(path)` 读取指定文件第一行后调用 `Activate()`，会写入默认 `LicensePath()`。
- GUI 激活同样写入 `LicensePath()`；如果设置了 `IV_LICENSE_PATH`，写的是环境变量指向的文件。
- 如果目标目录不可写，激活在当前进程内有效，但重启后不会保留。
- 删除 `license.lic` 后，下次启动回退基础版。

---

## 10. 验证

GUI 验证：

1. 启动 `ImageViewApp.exe`。
2. 打开 `Help > License / Activate Pro`，确认显示 `Edition: Pro`。
3. 确认 `Licensed to` 和 `License expires` 与签发内容一致；永久授权不显示到期时间。
4. 重启 App，确认仍为 Pro。

命令行验证：

1. 运行 `formattrans`、`scale` 或 `rotate` 并带 `--hw`。
2. 确认没有出现 `GPU acceleration requires the Pro edition; falling back to CPU.`。
3. 如果仍回退 CPU，先检查 GPU/驱动和 OpenGL 3.3，再检查许可证；两者是独立问题。

代码验证：

```cpp
Edition::Initialize();
if (!Edition::IsPro()) {
    // 读取 Edition::Get().error 查看拒绝原因
}
const bool gpu = Edition::HasFeature(Edition::Feature::Gpu);
const bool batch = Edition::HasFeature(Edition::Feature::Batch); // 基础版为 true（仅 CPU）
```

建议的验证矩阵：

| 用例 | 预期 |
|------|------|
| 有效、不绑定设备、未过期 | Pro |
| 有效、绑定当前 Machine ID | Pro |
| 绑定其他 Machine ID | Basic，`license is bound to a different machine` |
| 已过期 | Basic，`license expired on YYYY-MM-DD` |
| 激活码被修改 | Basic，`license signature is invalid` |
| 无许可证文件 | Basic，`no license file` |
| 文件名不是 `license.lic` 且未设 `IV_LICENSE_PATH` | Basic，`no license file` |

---

## 11. 错误与排查

| 错误字符串 | 含义 | 处理建议 |
|------------|------|----------|
| `no license file` | 默认路径或 `IV_LICENSE_PATH` 指向的文件不存在 | 检查文件名、目录和权限；确认环境变量是否指向错误位置 |
| `license is empty` | 激活码为空或只有空白字符 | 重新复制完整激活码 |
| `unsupported license format` | 不是以 `IV1` 开头 | 确认复制的是激活码，不是 Base64 片段或说明文字 |
| `malformed license code` | 不是恰好两段 `.` 分隔 | 确认激活码没有被换行、截断或拼接 |
| `license payload is not valid base64` | payload 或签名段无法解码 | 激活码损坏，重新签发 |
| `license signature is invalid` | 内容被修改或使用了不匹配的密钥 | 重新签发；确认签发工具与程序版本匹配 |
| `license is not a Pro edition` | payload 中 `edition` 不是 `pro` | 使用 `ImageViewLicenseTool` 生成 Pro 许可证 |
| `license expired on YYYY-MM-DD` | 到期日早于本机当天 | 续签或检查系统时间 |
| `license is bound to a different machine` | Machine ID 不匹配或当前机器取不到 Machine ID | 在目标机器重新获取 Machine ID 后签发 |

排查顺序：

1. 确认 `LicensePath()` 实际指向哪个文件（`IV_LICENSE_PATH` 优先）。
2. 确认文件第一行以 `IV1.` 开头，且没有 BOM/UTF-16。
3. 用 `ImageViewLicenseTool` 重新生成并自校验。
4. 检查设备绑定、到期日和系统时间。
5. 仍失败时检查程序版本与签发工具是否使用同一份密钥。

---

## 12. 安全与运维

- **工具不对外**：`ImageViewLicenseTool` 只存在于构建产物或受控机器，不进入面向最终用户的便携包或安装包；源码只在受控仓库中维护。
- **激活码即凭证**：不绑定设备的激活码可以被复制到其他机器；对外分发优先绑定 Machine ID。
- **最小暴露**：不要提交激活码、`license.lic`、Machine ID 或签发工具到公开仓库；工单和截图中应脱敏。
- **密钥管理**：`kLicenseKey` 内嵌在 `ImageViewLib/license/edition.cpp`。对称方案下，能从程序二进制提取密钥即可伪造许可证，因此它只能用于授权管理和篡改检测，不能替代服务端授权或非对称签名。
- **密钥轮换**：密钥泄露时，需要修改 `edition.cpp` 中的密钥并重新构建签发工具、App 和全部 CLI，旧许可证同时失效。
- **时钟依赖**：到期判断使用本机时间，回拨系统时钟可能延长有效期；对高价值授权应结合合同和交付记录管理。
- **离线特性**：校验过程不联网、不上传许可证或机器信息；删除 `license.lic` 即回退基础版。
- **归档**：按客户保存许可证文件、授权对象、Machine ID、签发日期、到期日和交付记录，便于续签和审计。

---

## 13. 端到端 Runbook

```text
[ ] 1. 构建 ImageViewLicenseTool
[ ] 2. 在目标机器获取 Machine ID（需要绑定时）
[ ] 3. 生成激活码，确认退出码为 0
[ ] 4. 以 ASCII/UTF-8 无 BOM 保存为 license.lic
[ ] 5. 部署到可执行文件目录，或设置 IV_LICENSE_PATH
[ ] 6. GUI 检查 Edition: Pro、授权对象和到期日
[ ] 7. CLI 使用 --hw 验证不再回退 CPU
[ ] 8. 重启 App 验证许可证持久化
[ ] 9. 归档许可证文件与签发记录
```

---

## 14. 相关文档

- [基础版/专业版与离线授权说明](edition-guide.md)
- [ImageViewer 用户手册（GUI + 命令行）](imageviewer-user-manual.md)
- [ImageViewUtils 命令行工具使用说明](imageviewutils-guide.md)
- [编译指南](build-guide.md)
- [第三方许可证与商业使用说明](licenses.md)
- [隐私策略](privacy-policy.md)
