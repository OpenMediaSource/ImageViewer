# ImageViewer

[简体中文](README.md) | English

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++ Standard](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![Build System](https://img.shields.io/badge/build-CMake-green.svg)](https://cmake.org/)
[![Download](https://img.shields.io/badge/download-Releases-blue.svg)](https://github.com/OpenMediaSource/ImageViewer/releases)

**ImageViewer is a cross-platform (Windows / Linux / macOS) open-source image viewing and processing toolkit**: a single project containing a GUI image viewer, batch-processing tools, command-line tools, and a reusable C++ image-processing core library. It works as an everyday image viewer and is also aimed at image-quality evaluation, format research, and HDR content processing—tasks that ordinary viewers ignore and professional suites make unnecessarily heavy.

In one sentence: **see more (40+ file formats plus raw pixel formats), compare accurately (PSNR / MSE / MD5 and byte-level comparison), and go further (a custom-designed CPU core library with optional GPU plugin acceleration)—all fully offline and ready out of the box.**

---

## Table of Contents

- [Highlights](#highlights)
- [Comparison with Similar Projects](#comparison-with-similar-projects)
- [Architecture](#architecture)
- [Plugins and Licensing](#plugins-and-licensing)
- [Screenshots](#screenshots)
- [Documentation](#documentation)
- [Supported Image Formats](#supported-image-formats)
- [Third-Party Dependencies](#third-party-dependencies)
- [Build Guide](#build-guide)
- [Usage](#usage)
- [Contributing](#contributing)
- [Privacy Policy](#privacy-policy)
- [License](#license)

---

## Highlights

- **📷 Format coverage far beyond ordinary image viewers** — In addition to common formats such as PNG, JPEG, WebP, HEIF, AVIF, TIFF, and GIF, ImageViewer supports **RGB / YUV / GRAY / BAYER raw pixel data** (including NV12 Tiled), Camera RAW, DDS / KTX, Radiance HDR, SVG, and PSD. Codec debugging and algorithm validation no longer require custom parsing scripts.
- **🔬 Engineering-grade image comparison** — Compare mode provides side-by-side A/B comparison, a byte-level hex viewer, and one-click **PSNR / MSE / MD5** computation—a direct way to evaluate transcoding, scaling, and color-matrix differences.
- **🌗 End-to-end HDR support** — 10/12-bit PQ/HLG HEIF/AVIF images are decoded without losing precision, and the CPU core library includes HDR→SDR tone mapping (open an HDR image and get a displayable result immediately). SDR→HDR and accelerated HDR→SDR processing are provided by the optional plugin.
- **⚡ Optional GPU acceleration** — Anime4K upscaling (Upscale to 4K), restoration, deblurring, and batch watermarking are provided by a separate plugin. The plugin runs in an **isolated sandbox process**, so a plugin crash cannot take down the main application; without the plugin, all other features remain available and plugin-dependent menu items are disabled.
- **🧰 Batch processing + command line** — Batch format conversion, batch scaling, and batch renaming work out of the box. Four command-line tools—`formattrans`, `scale`, `rotate`, and `imgproc`—make scripting and pipeline integration straightforward.
- **📦 Portable package with no runtime dependency** — Built with the MSVC static CRT, the portable package does not require the VC++ Redistributable: extract and run. Linux x64 / ARM64 and macOS arm64 / x64 are supported.
- **🔒 Fully offline** — No network access, no data collection, no ads, and no update pop-ups. The behavior is auditable because the project is open source under MIT.
- **🧱 Reusable core library** — `ImageViewLib` provides an OpenCV-like `Mat` API, a unified format enum with capability queries, zero-copy `ImageBuffer`, EXIF metadata, and performance statistics, and can be embedded directly in your own C++ projects.

---

## Comparison with Similar Projects

| Aspect | ImageViewer | Common open-source viewers<br>(ImageGlass / nomacs, etc.) | Common free viewers<br>(IrfanView / Honeyview, etc.) |
|------|-------------|--------------------------------------------|----------------------------------------------|
| License | MIT; complete reusable C++ source | Open source | Mostly closed source; free but source is not reusable |
| Platforms | Windows / Linux / macOS (x64 / ARM64) | Mostly Windows-focused | Mostly Windows-focused |
| Raw pixel formats (YUV/RAW/BAYER dumps) | ✅ Built in, including NV12 Tiled | ❌ Rarely supported | ⚠️ A few require plugins and offer limited options |
| Image-quality comparison (PSNR / MD5 / byte-level) | ✅ Built-in Compare mode | ❌ | ❌ |
| HDR (PQ/HLG decoding + SDR↔HDR conversion) | ✅ Decoding and HDR→SDR built in; SDR→HDR via plugin | ⚠️ Usually display-only | ⚠️ Usually display-only |
| GPU upscaling / restoration / deblurring | ✅ Anime4K plugin (optional, process-isolated) | ❌ | ❌ |
| Portable package with no runtime dependency | ✅ Static CRT; extract and run | ⚠️ Usually requires a framework runtime | ⚠️ Mostly installer-based |
| Privacy | ✅ Fully offline, zero telemetry | ✅ | ⚠️ Some include network components |
| Programmable extensions (C ABI plugin + wire protocol) | ✅ Open contract; third parties can implement plugins | ❌ | ⚠️ Closed plugin architecture |

Positioning: general-purpose image viewers answer “open an image.” ImageViewer goes further to help you **inspect** images—what raw data actually looks like, how much two processing results differ, and how HDR content appears on an SDR display—and to **accelerate** image processing by handing heavy work such as upscaling, restoration, and batch watermarking to an optional GPU plugin.

---

## Architecture

```
┌──────────────────────────────────────────────────────┐
│                     ImageViewer                      │
├───────────────────┬──────────────────┬───────────────┤
│ ImageViewApp      │ ImageViewLib     │ ImageViewUtils│
│ (GUI viewer)      │ (CPU core lib)   │ (CLI tools)   │
├───────────────────┴──────────────────┴───────────────┤
│              ImageViewTest (unit tests)              │
└──────────────────────────────────────────────────────┘
        │ out-of-process plugin (optional, released separately as imagegl-plugin)
        ▼
   imagegl-plugin (GPU operator implementation)
```

### ImageViewApp — GUI Image Viewer

A cross-platform desktop image viewer built on **Dear ImGui** + **OpenGL** (GLFW), covering viewing, comparison, and nine batch/single-image processing modes:

| Category | Modes |
|------|------|
| Viewing | Viewer (multiple windows), Compare (byte-level + PSNR/MSE/MD5) |
| Batch (CPU) | Batch format conversion, batch scaling, batch renaming, batch watermarking (CPU fallback) |
| Batch (plugin) | Batch post-processing; batch watermarking prefers the plugin when available |
| Single-image acceleration (plugin) | Upscale to 4K, Restore, SDR to HDR, HDR to SDR |

It also supports asynchronous loading, zooming/panning, a pixel probe, EXIF and file-information panels, a hex viewer, an English/Chinese UI, and performance statistics. Batch post-processing and single-image acceleration require the out-of-process imagegl plugin; batch watermarking automatically falls back to the CPU when the plugin is missing, while the remaining plugin-dependent menu items are disabled with the searched paths and failure reason displayed.

See the [ImageViewer project overview](doc/imageviewer-overview.md) for a general introduction. The plugin architecture, C ABI, wire protocol, and shared-memory transport are described in the [plugin design](doc/imageviewer-plugin-design.md).

### ImageViewLib — Image Processing Core Library

A CPU static library wrapping image I/O (including Radiance HDR, SVG rasterization, and 10/12-bit HEIF/AVIF), the `Mat` container, the format system, format conversion, scaling/rotation/denoising, histograms and PSNR, EXIF metadata, MD5, logging, and performance statistics. GPU/OpenGL modules have been moved out of this library and are provided by imagegl-plugin.

The public API, header inventory, error codes, and usage examples are documented in the [ImageViewLib public API guide](doc/imageviewlib-api.md); bit depths and plane layouts for each format are in the [ImageViewLib format guide](ImageViewLib/README.md).

### ImageViewUtils — Command-Line Tools

A collection of command-line image-processing tools built on ImageViewLib: `formattrans` (format conversion), `scale` (scaling), `rotate` (rotation), and `imgproc` (one-stop processing for ordinary images). The tools still accept the `--hw` option, but GPU acceleration has moved to imagegl-plugin; they now print a notice and fall back to the CPU.

Options, examples, and INI configuration are documented in the [ImageViewUtils command-line guide](doc/imageviewutils-guide.md).

### ImageViewTest — Unit Tests

A Google Test-based unit-test project covering `Mat`, format conversion, codecs, HDR tone mapping, CPU watermarking, EXIF metadata, batch job path planning, and performance statistics. GPU-specific suites (Anime4K, GL HDR→SDR, SDR→HDR) moved to imagegl-plugin with the GPU module and are no longer compiled in the CPU build.

Build instructions, test execution, filtering, and coverage are documented in the [ImageViewTest unit-test guide](doc/imageviewtest-guide.md).

---

## Plugins and Licensing

GPU-related functionality is not part of this repository's binaries. It is released by the separate open-source [imagegl-plugin](https://github.com/OpenMediaSource/imagegl-plugin) repository, with its source available under **GPL-3.0**:

- Download: obtain the bundle for your platform/architecture from [imagegl-plugin Releases](https://github.com/OpenMediaSource/imagegl-plugin/releases) (`imagegl-plugin-<arch>-<version>.zip`, or `.tar.gz` on Linux). Extract it to obtain the plugin and license under `plugins/imagegl/`.
- Plugin file: `plugins/imagegl/imagegl_plugin.dll` (`libimagegl_plugin.so` on Linux, `libimagegl_plugin.dylib` on macOS), with the `imagegl_plugin.lic` license in the same directory.
- Sandbox host: the portable package bundles `ivplugin-host` (`ivplugin-host.exe` on Windows), which loads the plugin in a separate process.
- Discovery order: `IMAGEVIEWER_PLUGIN_MANIFEST` (or `<exe>/plugins/plugins.conf`) takes priority; when no manifest exists, legacy single-plugin discovery checks `<exe>/plugins/imagegl/` → `<exe>/plugins/` → `<exe>/` and the same layout one directory below. On macOS, the `.app` looks for plugins beside the bundle by default (`<app-parent>/plugins/`, with the manifest at `<app-parent>/plugins/plugins.conf`); plugins are not placed in `Contents/MacOS`. A manifest can assign priorities to each plugin and per-operation priorities, and the `Image Accelerate` and `Plugin` menus display the actual load result, priority, and failure reason.
- Local development: use `-DIMAGEVIEWER_PLUGIN_DLL=...` and `-DIMAGEVIEWER_PLUGIN_LICENSE=...` to stage the plugin and license after building, for local testing only. On Windows/Linux they are staged under `<app>/plugins/imagegl/`; on macOS they are staged beside the `.app` under `plugins/imagegl/`. The portable package **does not include** plugins or licenses; the packaging script removes and verifies them.
- Open-source licensing and runtime licenses are separate: GPL-3.0 governs the plugin source and derivative works, while the runtime-checked `imagegl_plugin.lic` is issued by the plugin maintainers and is not part of the open-source code. Building from source with `IMAGEGL_LICENSE_ENFORCE=OFF` produces a self-use build without the license gate; see the plugin repository README for build steps.

Plugin availability controls whether `Image Accelerate`, `Batch > Batch Post-process`, and `Operation > Deblur...` in image windows are enabled. `Batch > Batch Watermark` is always available and automatically falls back to the CPU when the plugin is unavailable.

---

## Screenshots

### ImageViewer — Main Window

![ImageViewer main window](resource/res/main-window.JPG)

---

## Documentation

> The linked guides are currently written in Chinese.

| Document | Contents |
|------|------|
| [ImageViewer project overview](doc/imageviewer-overview.md) | Project positioning, architecture, plugin mechanism, format capabilities, and build overview |
| [ImageViewer feature guide](doc/imageviewer-features.md) | Core capabilities and typical use cases organized by value |
| [Build guide](doc/build-guide.md) | Build targets, build system, per-platform builds, building Linux packages in WSL, optional features, unit tests, and portable packaging |
| [ImageViewer GUI manual](doc/imageviewer-app-manual.md) | GUI modes, menus, viewing/comparison/batch/watermarking/frame splitting, shortcuts, and screenshot checklist |
| [ImageViewLib public API guide](doc/imageviewlib-api.md) | `Mat`, format system, read/write, conversion, processing, HDR, metadata, logging, and performance statistics |
| [Plugin design (out-of-process plugins and zero-copy)](doc/imageviewer-plugin-design.md) | Layered architecture, C ABI and wire protocol, shared-memory arena, threading and error model, and benchmark results |
| [ImageViewUtils command-line guide](doc/imageviewutils-guide.md) | `formattrans`/`scale`/`rotate`/`imgproc` options, examples, INI configuration, and color matrices |
| [ImageViewTest unit-test guide](doc/imageviewtest-guide.md) | Test structure, build, CTest, filtering, and coverage scope |
| [ImageViewLib format guide](ImageViewLib/README.md) | Bit widths, effective bit depths, and plane layouts for each format |
| [Third-party licenses and commercial use](doc/licenses.md) | Dependency inventory, license obligations, and release checklist |
| [Privacy policy](doc/privacy-policy.md) | Offline operation and personal-information practices |
| [Coding style](doc/CODING_STYLE.md) | Naming, comments, and code conventions |

---

## Supported Image Formats

ImageViewer supports file formats including PNG, JPEG, BMP, GIF, TIFF, TGA, PSD, WebP, PPM/PGM/PBM, XBM/XPM, QOI, ICO/CUR, ICNS, DDS, KTX, Radiance HDR, SVG, HEIF/AVIF (optional), and Camera RAW (optional), as well as RGB, YUV, GRAY, and BAYER raw pixel formats. Actual read/write capability depends on which third-party libraries are enabled at build time.

- Read-only formats: ICO/CUR, ICNS, DDS (uncompressed + DXT1/3/5), KTX (uncompressed KTX1 subset), Radiance `.hdr`, SVG (rasterized to RGBA at its intrinsic size), and PSD (composite image only; layers are not preserved). HEIF/HEIC is decode-only, while AVIF can write 8-bit and 10/12-bit images.
- Multi-frame reading: GIF and multi-page TIFF can return all frames through `ImReadAll()`; native multi-frame raw pixel files can be split frame by frame in the image window under `Operation > Split Frames...`.
- High bit depth: 10/12-bit HEIF/AVIF preserves precision through `ImageBuffer` + `ReadFrame16()`; regular `ImRead()` returns 8-bit display data (HDR is tone-mapped automatically).

For format enums, read/write capability queries, conversion interfaces, and the complete format specification, see the [ImageViewLib public API guide](doc/imageviewlib-api.md). For GUI format selection, manual raw-pixel configuration, and batch processing, see the [ImageViewer GUI manual](doc/imageviewer-app-manual.md).

---

## Third-Party Dependencies

| Library | Version | Purpose | License | Commercial use |
|----|------|------|------|----------|
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.92.8 WIP | GUI framework | MIT | Allowed |
| [GLAD2](https://github.com/Dav1dde/glad) | 0.1.36 | OpenGL function loading (submodule retained; the UI now uses ImGui's built-in loader) | MIT | Allowed |
| [GLFW](https://github.com/glfw/glfw) | 3.4 | Window and OpenGL context management | Zlib | Allowed |
| [Eigen](https://eigen.tuxfamily.org/) | 3.x | Linear algebra / matrix operations | MPL-2.0 | Allowed (modified files must be published) |
| [stb](https://github.com/nothings/stb) | v2.30 (submodule) | PNG/JPEG/BMP/HDR codecs | MIT / Public Domain | Allowed |
| [TinyTIFF](https://github.com/jkriege2/TinyTIFF) | 4.0.1 | TIFF read/write | LGPL-3.0 | Allowed (requires relinkable static linking) |
| [libwebp](https://github.com/webmproject/libwebp) | v1.6.0 | WebP codec | BSD-3-Clause | Allowed |
| [libheif](https://github.com/strukturag/libheif) | v1.23.0 | HEIF/AVIF codec | LGPL-3.0 | Allowed (requires relinkable static linking) |
| [libde265](https://github.com/strukturag/libde265) | v0.1-2549 | HEVC decoding (libheif dependency) | LGPL-3.0 | Allowed (requires relinkable static linking) |
| [aom](https://aomedia.googlesource.com/aom) | latest | AV1 codec (libheif dependency) | BSD-2-Clause + PATENTS | Allowed |
| [giflib](https://giflib.sourceforge.net/) | latest | GIF read/write | MIT | Allowed |
| [LibRaw](https://github.com/LibRaw/LibRaw) | 0.22.0 | Camera RAW decoding | LGPL-2.1 / CDDL-1.0 | Allowed (LGPL requires relinkable linking) |
| [nanosvg](https://github.com/memononen/nanosvg) | latest | SVG parsing and rasterization | Zlib | Allowed |
| [Tiny JPEG Encoder](https://github.com/serge-rgb/TinyJPEG) | latest | JPEG encoding | Public Domain | Allowed |
| [Anime4K](https://github.com/bloc97/Anime4K) | latest | Upscaling/restoration/deblurring shaders (inside imagegl-plugin) | MIT | Allowed |
| [Google Test](https://github.com/google/googletest) | v1.18.0 (submodule) | Unit-testing framework | BSD-3-Clause | Allowed (tests only) |
| [imageinfo](https://github.com/xiaozhuai/imageinfo) | latest | Image-format detection | MIT | Allowed |
| [dirent](https://github.com/tronkko/dirent) | latest | Directory traversal | MIT | Allowed |

> All of the components above permit commercial use. When distributing binaries, retain copyright and license notices and comply with the applicable LGPL/MPL obligations. The complete inventory, versions, and compliance procedures are in the [third-party licenses and commercial use guide](doc/licenses.md). The imagegl plugin and its license are released separately by the plugin repository and are not distributed in this repository's portable package.

---

## Build Guide

ImageViewer uses CMake and supports Windows (MSVC / MinGW), Linux (x64 and aarch64 cross-compilation), and macOS (AppleClang, arm64 / x64, single-architecture builds). Common targets:

| Target | Output |
|------|------|
| `ImageViewApp` | GUI (the plugin runtime comes from the `ivplugin-client` submodule) |
| `ImageView` | CPU core static library |
| `formattrans` / `scale` / `rotate` / `imgproc` | Command-line tools |
| `ImageViewTest` | Unit tests |
| `package_ImageViewApp_portable` | Portable package (app + CLI tools + sandbox host, excluding plugins and licenses) |

For example, with MinGW:

```bash
git submodule update --init --recursive
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ImageViewApp ivplugin-host --parallel 8
```

Windows MSVC builds use the static CRT, so the portable package does not depend on `VCRUNTIME140.dll`, `MSVCP140.dll`, or the VC++ Redistributable. macOS builds produce an `ImageViewer.app` bundle containing resources and the sandbox host. For the target list, toolchain requirements, per-platform commands, optional features, tests, and packaging, see the [build guide](doc/build-guide.md). Linux packages can also be built in WSL 2; see [Building the Linux version in WSL](doc/build-guide.md#wsl-构建-linux-版本).

CI and releases: `.github/workflows/ci.yml` runs configure/build/ctest for Windows MSVC x64, Linux GCC x64, and macOS AppleClang arm64 on pushes and pull requests. `.github/workflows/release.yml` verifies that a pushed `vX.Y.Z` tag matches `app/version.h` and packages six portable builds: Windows x64/ARM64, Linux x64/ARM64, and macOS arm64/x64.

---

## Usage

- GUI: see the [ImageViewer GUI manual](doc/imageviewer-app-manual.md) for modes, menus, shortcuts, and plugin status, and the [ImageViewer feature guide](doc/imageviewer-features.md) for capabilities and typical scenarios.
- Command-line tools: see the [ImageViewUtils command-line guide](doc/imageviewutils-guide.md) for `formattrans`, `scale`, `rotate`, and `imgproc` options and examples.
- Unit tests: see the [ImageViewTest unit-test guide](doc/imageviewtest-guide.md) for building, CTest, filtering, and coverage scope.

---

## Contributing

Contributions of all kinds are welcome, including:

- 🐛 Reporting bugs or submitting feature requests
- 📝 Improving documentation and comments
- 🔧 Fixing bugs or implementing new features
- 🧪 Writing unit tests
- 🎨 Improving UI/UX design

### Contribution Workflow

1. Fork this repository
2. Create a feature branch (`git checkout -b feature/amazing-feature`)
3. Commit your changes (`git commit -m 'feat: add amazing feature'`)
4. Push to the branch (`git push origin feature/amazing-feature`)
5. Open a Pull Request

### Code Style

- C++17
- Follow the naming and commenting style of surrounding code
- See [doc/CODING_STYLE.md](doc/CODING_STYLE.md) for detailed conventions

---

## Privacy Policy

ImageViewer is a completely offline local application. It does not collect any personal information or perform network communication. See the [privacy policy](doc/privacy-policy.md) for details.

---

## License

This project is open source under the [MIT License](LICENSE), permitting commercial use, modification, and redistribution; copyright and license notices must be retained when redistributing.

Third-party libraries remain under their respective licenses, all of which permit commercial use. Some LGPL / MPL components carry source-publication or relinkable-linking obligations. See the [third-party licenses and commercial use guide](doc/licenses.md) for the complete inventory and compliance guidance.
