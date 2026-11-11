# 基础版 / 专业版与离线授权说明

ImageViewer 采用单一安装包，通过离线激活码在运行时切换 **基础版（Basic）** 与 **专业版（Pro）**。基础版不启用任何 GPU 加速；专业版解锁 GPU 加速、批量操作与图像加速能力。

---

## 1. 功能对照

| 功能 | 基础版 | 专业版 |
|------|:------:|:------:|
| 图像查看器 / 对比模式 | ✅ | ✅ |
| 单图格式转换 | ✅（CPU） | ✅（CPU + GPU） |
| 单图缩放 | ✅（CPU） | ✅（CPU + GPU） |
| 单图去噪 | ✅（CPU） | ✅（CPU + GPU） |
| 批量格式转换 | ❌ | ✅ |
| 批量缩放 | ❌ | ✅ |
| 图像加速：Upscale to 4K（Anime4K） | ❌ | ✅ |
| 图像加速：Restore | ❌ | ✅ |
| 图像加速：SDR to HDR | ❌ | ✅ |
| 隐式 GPU 加速（>1080p 转换/去噪、RGBA 缩放） | ❌（强制 CPU） | ✅ |
| 命令行 `--hw` | ❌（回退 CPU 并提示） | ✅ |

> 基础版中专业功能在菜单里可见但处于置灰状态，并显示「Upgrade to Pro...」入口，便于升级。

---

## 2. 版本判定与 GPU 策略

- 版本来自许可证文件或激活码，不写入普通配置文件，避免被简单篡改。
- 启动时加载许可证并调用 `ImageGL::SetGpuEnabled(Edition::IsPro())`：
  - 基础版：`GlGpuEnabled() == false`，所有 GPU 入口（headless 上下文创建、`GlFormatConvert`、`GlScale`、`GlDenoise`、`GlHdr*`、`GlRestore`、`GlDeblur`、`GlVideoPostProcess`）直接拒绝执行。
  - `Image::ImConvertFormat` / `ImScale` / `ImDenoise` 的自动 GPU 分派也受该开关保护，基础版一律走 CPU。
- 基础版甚至不会创建隐藏的 headless OpenGL 上下文。

---

## 3. 离线激活流程

### 3.1 用户侧

1. 打开 `Help > License / Activate Pro`。
2. 复制窗口中的 **Machine ID**（如需要设备绑定）。
3. 将 Machine ID 与购买信息提供给供应方，获取激活码。
4. 将激活码粘贴到输入框，点击 **Activate**。
5. 激活成功后立即生效，许可证写入可执行文件同目录的 `license.lic`。

### 3.2 供应方（离线签发）

使用构建产物中的 `ImageViewLicenseTool`（源码位于 `ImageViewUtils/licensetool/`）。该工具仅供内部签发使用，已从便携包打包列表中排除，不会随应用发布：

```bash
# 永久授权（不绑定设备）
ImageViewLicenseTool "ACME Corp"

# 带到期时间
ImageViewLicenseTool "ACME Corp" expires=2027-12-31

# 绑定设备
ImageViewLicenseTool "ACME Corp" machine=0123456789abcdef
```

输出即为激活码（`IV1.<payload>.<signature>`），可直接发给用户。签发工具会自校验后再输出。

---

## 4. 许可证格式与校验

- 激活码结构：`IV1.<base64url(payload)>.<base64url(signature)>`
- payload 为 `key=value;` 形式，包含 `edition`、`licensee`、`issued`、`expires`、`machine`、`features`。
- 签名算法：HMAC-SHA256（密钥内置于程序中）。验签失败、已过期或设备不匹配时自动回退基础版，且不会阻止程序启动。
- 许可证路径：默认 `可执行文件目录/license.lic`；可用环境变量 `IV_LICENSE_PATH` 覆盖（便于测试与部署）。

---

## 5. 安全边界说明

本项目主体采用 MIT 开源许可。运行时授权检查用于**区分功能版本**，并非强版权保护手段；拥有源码或二进制修改能力的用户可以绕过检查。若需要更强的防破解，应将专业版核心能力（如 Anime4K / HDR / GPU 模块）拆分为闭源动态库，或在构建期剥离基础版不需要的代码。

---

## 6. 命令行工具

`formattrans`、`scale`、`rotate`、`imgproc` 启动时同样加载许可证并应用 GPU 策略：

- 专业版：`--hw` 生效。
- 基础版：即使传入 `--hw`，也会打印提示并回退 CPU 执行，不会报错退出。
