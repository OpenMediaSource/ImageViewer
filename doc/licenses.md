# ImageViewer 许可证与商业使用说明

本文档汇总 ImageViewer 项目及其随附第三方组件的许可证信息，并说明是否允许商业使用、分发时需要履行哪些义务。

> 本文档基于仓库内现有许可证文件与上游声明整理，不构成法律意见。对外发布（尤其是闭源商业分发）前，建议由法务复核。

---

## 目录

- [项目许可证](#项目许可证)
- [商业使用结论](#商业使用结论)
- [第三方组件清单](#第三方组件清单)
- [静态链接与 LGPL 合规](#静态链接与-lgpl-合规)
- [发布检查清单](#发布检查清单)
- [维护说明](#维护说明)

---

## 项目许可证

本项目采用 **MIT License**，全文见根目录 [LICENSE](../LICENSE)。

MIT 许可证允许：

- 商业使用
- 修改、合并、发布、分发、再许可
- 私有使用（包括闭源分发）

唯一实质条件是：在所有副本或主要部分中保留版权声明和许可声明。软件按“原样”提供，不附带任何明示或默示担保。

> 说明：项目早期根 `LICENSE` 曾为 GNU GPL v3，与 README 中的 MIT 声明不一致；现已统一为 MIT。历史提交中的 GPL 文本不再适用于当前版本。

---

## 商业使用结论

**可以商业使用。**

- 项目自身代码为 MIT，允许闭源商业分发。
- 下表中的第三方组件也全部允许商业使用，但部分 LGPL / MPL 组件附带额外义务。
- 分发二进制时，必须随附本说明、项目 `LICENSE` 以及各第三方组件的许可证文本，并保留版权声明。
- 若使用默认构建（LGPL 组件静态链接），还需满足“可重链接”要求，详见[静态链接与 LGPL 合规](#静态链接与-lgpl-合规)。

---

## 第三方组件清单

| 组件 | 版本 / 位置 | 许可证 | 商业使用 | 主要义务 |
|------|-------------|--------|----------|----------|
| Dear ImGui | v1.62+，`ImageViewApp/imgui` | MIT | 允许 | 保留版权与许可声明 |
| GLAD2 | 0.1.36 生成，`ThirdParty/glad` | MIT（生成器） | 允许 | 保留声明；生成文件未附许可头，建议随发布附上 glad 许可 |
| GLFW | 3.4，`ThirdParty/glfw` | Zlib | 允许 | 保留声明；修改版需明确标注 |
| Eigen | 3.x，`ImageViewLib/Eigen` | MPL-2.0 | 允许 | 修改过的 MPL 文件需以 MPL-2.0 公开；未修改则保留声明即可 |
| stb | v2.30，`ImageViewLib/io/stb` | MIT 或 Public Domain（二选一） | 允许 | 选 MIT 时保留声明；选 Public Domain 无强制义务 |
| TinyTIFF | 4.0.1，`ImageViewLib/io/tinytiff` | LGPL-3.0 | 允许（附条件） | 静态链接分发需提供可重链接形式/目标文件、LGPL 全文与库源码 |
| libwebp | v1.6.0，`ImageViewLib/io/libwebp` | BSD-3-Clause | 允许 | 保留版权、许可与免责声明；不得用作者名义背书 |
| libheif | v1.23.0，`ImageViewLib/io/libheif` | LGPL-3.0（库）；示例与 wrapper 为 MIT | 允许（附条件） | 同 LGPL-3.0 静态链接义务 |
| libde265 | v0.1-2549，`ImageViewLib/io/libde265` | LGPL-3.0（库）；示例为 MIT | 允许（附条件） | 同 LGPL-3.0 静态链接义务 |
| aom | 随子模块，`ImageViewLib/io/aom` | BSD-2-Clause + AOM 专利许可 | 允许 | 保留声明；另需遵守 `PATENTS` 中的专利许可条款 |
| giflib | 随子模块，`ImageViewLib/io/giflib` | MIT | 允许 | 保留版权与许可声明 |
| LibRaw | 0.22.0，`ImageViewLib/io/libraw` | LGPL-2.1 或 CDDL-1.0（双许可） | 允许（附条件） | 选 LGPL-2.1 需可重链接；选 CDDL-1.0 需保留文件级 copyleft 与声明；LibRaw 另提供商业许可 |
| nanosvg | 随子模块，`ImageViewLib/io/nanosvg` | Zlib | 允许 | 保留声明；修改版需明确标注 |
| Tiny JPEG Encoder | `ImageViewLib/io/tinyjpg.h/.cpp` | Public Domain（上游声明） | 允许 | 无强制义务；建议保留来源说明 |
| Anime4K 着色器 | `ImageViewLib/opengl/shaders/anime4k` | MIT | 允许 | 保留版权与许可声明 |
| Google Test | v1.18.0（子模块），`ImageViewTest/gtest` | BSD-3-Clause | 允许 | 仅用于测试，不进入发布产物；保留声明 |
| imageinfo | `ImageViewLib/io/imageinfo.h` | MIT | 允许 | 保留版权与许可声明 |
| dirent | `ImageViewApp/plugins/imGuiFileDialog/dirent` | MIT | 允许 | 保留版权与许可声明 |

---

## 静态链接与 LGPL 合规

默认构建会启用以下组件（见 `ImageViewLib/io/CMakeLists.txt`）：

| CMake 选项 | 默认值 | 组件 | 链接方式 |
|------------|--------|------|----------|
| `WITH_LIBWEBP` | `ON` | libwebp | 静态库 |
| `WITH_LIBHEIF` | `ON` | libheif + libde265 + aom | 静态库 |
| `WITH_LIBRAW` | `ON` | LibRaw | 静态库 |
| `WITH_GIFLIB` | `ON` | giflib | 源码静态编译 |
| （无开关） | 始终 | TinyTIFF | 静态库 |

其中 **TinyTIFF、libheif、libde265、LibRaw** 为 LGPL 组件。LGPL 允许商业使用和闭源分发，但对**静态链接**有额外要求：

1. 随二进制提供 LGPL 组件的完整对应源码（含修改）。
2. 允许最终用户修改 LGPL 组件并重新链接应用程序。静态链接时通常需提供应用程序的目标文件（`.o` / `.obj`）或静态库，以及足够的构建/链接说明。
3. 附上 LGPL 许可证全文与版权声明。
4. 不得限制用户 reverse engineering 中为调试上述修改所必需的权利。

可选的合规方式：

- **动态链接** LGPL 组件（DLL / `.so`），并在发布包中附带对应库与源码。
- 保持静态链接，但随包提供可重链接所需的目标文件与说明。
- 对 LibRaw 选择 **CDDL-1.0** 许可，或向 LibRaw 购买商业许可（若不想承担 LGPL 义务）。
- 若不需要相关功能，可关闭 `WITH_LIBHEIF` / `WITH_LIBRAW`。注意 TinyTIFF 当前没有独立 CMake 开关，需移除/替换该子模块才能完全规避其 LGPL 义务。

> MIT 只覆盖项目自身代码；LGPL 义务针对 LGPL 组件及“可重链接”能力，不要求把整个项目改为 LGPL，也不要求公开项目自身源码。

---

## 发布检查清单

发布二进制（含商业版本）前确认：

- [ ] 附带根目录 `LICENSE`（MIT）。
- [ ] 附带本说明及所有第三方许可证全文。
- [ ] 保留各组件版权声明，未删除源码中的许可头。
- [ ] LGPL 组件已提供源码，并满足可重链接要求（或已改为动态链接）。
- [ ] 如修改过 MPL-2.0（Eigen）文件，已公开修改后的文件。
- [ ] 未使用作者名义为产品背书。
- [ ] 如使用 LibRaw 的 LGPL 选项，已满足 LGPL-2.1 第 6 条；否则改用 CDDL-1.0 或商业许可。
- [ ] 补充 glad 生成代码、TinyJPEG 等缺少独立许可文件的组件说明。

---

## 维护说明

- 新增或升级第三方组件时，同步更新本表与根 `README.md` 的依赖表。
- 组件版本以 `git submodule status` 输出为准。
- 许可证文本以各组件目录下的 `LICENSE` / `COPYING` 文件为准；上游变更后需重新核对。

---

## 相关文档

- [编译指南](build-guide.md)
- [ImageViewLib API 文档](imageviewlib-api.md)
- [项目 README](../README.md)
