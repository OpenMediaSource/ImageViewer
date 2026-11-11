#include "glscale.h"
#include "anime4k_pipeline.h"
#include "glconfig_internal.h"
#include "glheadless.h"
#include "gl_debug.h"

#include <cstddef>
#include <limits>
#include <mutex>
#include <string>
#include <vector>

namespace ImageGL
{

namespace {

std::once_flag g_shutdownHookOnce;
thread_local std::string g_lastError;

void SetError(const std::string& error)
{
    g_lastError = error;
    GlLog("[Scale] %s\n", error.c_str());
}

void CopyPipelineError()
{
    g_lastError = Anime4KPipeline::LastError();
}

unsigned char ClampByte(int value)
{
    if (value < 0) {
        return 0;
    }
    if (value > 255) {
        return 255;
    }
    return static_cast<unsigned char>(value);
}

void ResizeBilinearRgba(const unsigned char* src, int srcW, int srcH,
                        unsigned char* dst, int dstW, int dstH)
{
    for (int y = 0; y < dstH; ++y) {
        const double sy = (static_cast<double>(y) + 0.5) *
                          static_cast<double>(srcH) /
                          static_cast<double>(dstH) - 0.5;
        const double clampedY = sy < 0.0
            ? 0.0
            : (sy > static_cast<double>(srcH - 1)
                   ? static_cast<double>(srcH - 1)
                   : sy);
        const int y0 = static_cast<int>(clampedY);
        const int y1 = y0 + 1 < srcH ? y0 + 1 : y0;
        const double fy = clampedY - static_cast<double>(y0);

        for (int x = 0; x < dstW; ++x) {
            const double sx = (static_cast<double>(x) + 0.5) *
                              static_cast<double>(srcW) /
                              static_cast<double>(dstW) - 0.5;
            const double clampedX = sx < 0.0
                ? 0.0
                : (sx > static_cast<double>(srcW - 1)
                       ? static_cast<double>(srcW - 1)
                       : sx);
            const int x0 = static_cast<int>(clampedX);
            const int x1 = x0 + 1 < srcW ? x0 + 1 : x0;
            const double fx = clampedX - static_cast<double>(x0);

            const unsigned char* p00 = src +
                (static_cast<size_t>(y0) * srcW + x0) * 4;
            const unsigned char* p10 = src +
                (static_cast<size_t>(y0) * srcW + x1) * 4;
            const unsigned char* p01 = src +
                (static_cast<size_t>(y1) * srcW + x0) * 4;
            const unsigned char* p11 = src +
                (static_cast<size_t>(y1) * srcW + x1) * 4;

            unsigned char* out = dst +
                (static_cast<size_t>(y) * dstW + x) * 4;

            for (int c = 0; c < 4; ++c) {
                const double top = p00[c] * (1.0 - fx) + p10[c] * fx;
                const double bottom = p01[c] * (1.0 - fx) + p11[c] * fx;
                const double value = top * (1.0 - fy) + bottom * fy;
                out[c] = ClampByte(static_cast<int>(value + 0.5));
            }
        }
    }
}

void ShutdownScaleBackend()
{
    GlScaleResetConfig();
    Anime4KPipeline::Shutdown();
}

void EnsureShutdownHook()
{
    std::call_once(g_shutdownHookOnce, []() {
        if (!GlRegisterContextShutdownHook(&ShutdownScaleBackend)) {
            GlLog("[Scale] failed to register context shutdown hook\n");
        }
    });
}

} // namespace

int GlScaleConfigure(const GlScaleConfig* config)
{
    const int expectedSize = static_cast<int>(sizeof(GlScaleConfig));
    if (config == nullptr) {
        SetError("invalid scale config");
        return -1;
    }

    std::string error;
    if (!GlConfigInternal::ValidateStructSize(
            config->struct_size, expectedSize, error) ||
        !GlConfigInternal::IsKnownBackend(config->backend) ||
        !GlConfigInternal::ValidateTextureBudget(
            config->max_texture_mb, error)) {
        if (error == "unsupported config struct size") {
            error = "unsupported scale config struct size";
        } else if (error == "invalid max_texture_mb") {
            // Keep the public wording stable.
        } else if (error.empty()) {
            error = "invalid scale backend";
        }
        SetError(error);
        return -1;
    }

    Anime4KPipeline::Config next;
    next.enabled = config->enabled != 0;
    next.backend = static_cast<Anime4KPipeline::Backend>(config->backend);
    next.allowApproximate = config->allow_approximate != 0;
    next.maxTextureMb = config->max_texture_mb;

    if (!GlConfigInternal::ResolveChain(
            config->chain, next.chain, error)) {
        SetError(error);
        return -1;
    }

    if (next.chain.empty()) {
        std::string preset = config->preset == nullptr
                                 ? std::string()
                                 : GlConfigInternal::Lower(
                                       GlConfigInternal::Trim(config->preset));
        if (preset.empty()) {
            preset = "off";
        }
        if (!Anime4KPipeline::IsKnownPreset(preset)) {
            SetError("unknown preset '" + preset + "'");
            return -1;
        }
        next.preset = preset;
    } else {
        next.preset = "off";
    }

    if (next.chain.empty() && next.preset == "off") {
        next.enabled = false;
    }

    GlSetDebugEnabled(config->debug_log != 0);
    Anime4KPipeline::SetConfig(next);
    g_lastError.clear();
    return 0;
}

int GlScaleGetConfig(GlScaleConfig* out)
{
    const int expectedSize = static_cast<int>(sizeof(GlScaleConfig));
    if (out == nullptr ||
        (out->struct_size != 0 && out->struct_size < expectedSize)) {
        SetError("invalid scale config output");
        return -1;
    }

    const Anime4KPipeline::Config config = Anime4KPipeline::GetConfig();

    thread_local std::string preset;
    thread_local std::string chain;
    preset = config.preset;
    chain = GlConfigInternal::JoinChain(config.chain);

    out->struct_size = expectedSize;
    out->enabled = config.enabled ? 1 : 0;
    out->preset = preset.c_str();
    out->chain = chain.c_str();
    out->backend = static_cast<GlGpuBackend>(config.backend);
    out->allow_approximate = config.allowApproximate ? 1 : 0;
    out->max_texture_mb = config.maxTextureMb;
    out->debug_log = GlIsDebugEnabled() ? 1 : 0;
    g_lastError.clear();
    return 0;
}

void GlScaleResetConfig(void)
{
    GlSetDebugEnabled(false);
    Anime4KPipeline::ResetConfig();
    g_lastError.clear();
}

bool GlScaleIsAvailable(void)
{
    if (!GlGpuEnabled())
        return false;
    EnsureShutdownHook();
    if (!Anime4KPipeline::IsAvailable()) {
        CopyPipelineError();
        return false;
    }
    g_lastError.clear();
    return true;
}

const char* GlScaleLastError(void)
{
    return g_lastError.c_str();
}

int GlScale(const unsigned char* src, int srcW, int srcH,
            unsigned char* dst, int dstW, int dstH)
{
    if (!GlGpuEnabled()) {
        SetError("GPU acceleration is disabled");
        return -1;
    }
    EnsureShutdownHook();
    GlLog("[Scale] GlScale src=%p %dx%d dst=%p %dx%d\n",
          static_cast<const void*>(src), srcW, srcH,
          static_cast<void*>(dst), dstW, dstH);

    if (src == nullptr || dst == nullptr ||
        srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) {
        SetError("invalid Anime4K image arguments");
        return -1;
    }

    const Anime4KPipeline::Config config = Anime4KPipeline::GetConfig();
    if (!config.enabled ||
        config.backend == Anime4KPipeline::Backend::Cpu) {
        SetError("Anime4K is disabled");
        return -1;
    }

    const long long width2 = static_cast<long long>(srcW) * 2;
    const long long height2 = static_cast<long long>(srcH) * 2;
    const long long width4 = static_cast<long long>(srcW) * 4;
    const long long height4 = static_cast<long long>(srcH) * 4;
    const bool exact2x = dstW == width2 && dstH == height2;
    const bool exact4x = dstW == width4 && dstH == height4;
    if (!exact2x && !exact4x && !config.allowApproximate) {
        SetError("Anime4K requires an exact 2x or 4x target");
        return -1;
    }

    GlHeadlessScope context;
    if (!context.IsValid()) {
        SetError("failed to initialize headless OpenGL context");
        return -1;
    }
    if (!GlHeadlessSupportsGL33()) {
        SetError("Anime4K requires OpenGL 3.3");
        return -1;
    }

    if (exact2x || exact4x) {
        const int result = Anime4KPipeline::Scale(
            src, srcW, srcH, dst, dstW, dstH);
        if (result != 0) {
            CopyPipelineError();
            return result;
        }
        g_lastError.clear();
        return 0;
    }

    int factor = 0;
    if (dstW >= width4 && dstH >= height4) {
        factor = 4;
    } else if (dstW >= width2 && dstH >= height2) {
        factor = 2;
    }
    if (factor == 0) {
        SetError("Anime4K approximate scaling requires at least 2x");
        return -1;
    }

    const long long intermediateW = static_cast<long long>(srcW) * factor;
    const long long intermediateH = static_cast<long long>(srcH) * factor;
    if (intermediateW > std::numeric_limits<int>::max() ||
        intermediateH > std::numeric_limits<int>::max()) {
        SetError("Anime4K intermediate image too large");
        return -1;
    }

    const int iw = static_cast<int>(intermediateW);
    const int ih = static_cast<int>(intermediateH);
    std::vector<unsigned char> intermediate(
        static_cast<size_t>(iw) * static_cast<size_t>(ih) * 4);

    const int result = Anime4KPipeline::Scale(
        src, srcW, srcH, intermediate.data(), iw, ih);
    if (result != 0) {
        CopyPipelineError();
        return result;
    }

    ResizeBilinearRgba(intermediate.data(), iw, ih, dst, dstW, dstH);
    g_lastError.clear();
    GlLog("[Scale] approximate scale %dx%d -> %dx%d via %dx%d\n",
          srcW, srcH, dstW, dstH, iw, ih);
    return 0;
}

} // namespace ImageGL
