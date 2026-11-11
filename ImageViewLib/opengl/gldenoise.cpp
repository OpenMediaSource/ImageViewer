#include "gldenoise.h"
#include "anime4k_pipeline.h"
#include "glconfig_internal.h"
#include "glheadless.h"
#include "gl_debug.h"

#include <mutex>
#include <string>
#include <vector>

namespace ImageGL
{

namespace {

constexpr const char* kMedianShader =
    "Anime4K_Denoise_Bilateral_Median.glsl";
constexpr const char* kMeanShader =
    "Anime4K_Denoise_Bilateral_Mean.glsl";
constexpr const char* kModeShader =
    "Anime4K_Denoise_Bilateral_Mode.glsl";

struct Settings
{
    bool enabled = false;
    GlDenoiseMode mode = GL_DENOISE_OFF;
    std::vector<std::string> chain;
    GlGpuBackend backend = GL_GPU_BACKEND_AUTO;
    int maxTextureMb = 0;
    bool debugLog = false;
};

std::mutex g_settingsMutex;
Settings g_settings;
thread_local std::string g_lastError;

void SetError(const std::string& error)
{
    g_lastError = error;
    GlLog("[Denoise] %s\n", error.c_str());
}

void CopyPipelineError()
{
    g_lastError = Anime4KPipeline::LastError();
}

bool IsKnownMode(GlDenoiseMode mode)
{
    return mode == GL_DENOISE_OFF ||
           mode == GL_DENOISE_BILATERAL_MEDIAN ||
           mode == GL_DENOISE_BILATERAL_MEAN ||
           mode == GL_DENOISE_BILATERAL_MODE;
}

const char* ShaderForMode(GlDenoiseMode mode)
{
    switch (mode) {
    case GL_DENOISE_BILATERAL_MEDIAN:
        return kMedianShader;
    case GL_DENOISE_BILATERAL_MEAN:
        return kMeanShader;
    case GL_DENOISE_BILATERAL_MODE:
        return kModeShader;
    case GL_DENOISE_OFF:
        break;
    }
    return nullptr;
}

} // namespace

int GlDenoiseConfigure(const GlDenoiseConfig* config)
{
    const int expectedSize = static_cast<int>(sizeof(GlDenoiseConfig));
    if (config == nullptr) {
        SetError("invalid denoise config");
        return -1;
    }

    std::string error;
    if (!GlConfigInternal::ValidateStructSize(
            config->struct_size, expectedSize, error)) {
        SetError("unsupported denoise config struct size");
        return -1;
    }
    if (!GlConfigInternal::IsKnownBackend(config->backend)) {
        SetError("invalid denoise backend");
        return -1;
    }
    if (!GlConfigInternal::ValidateTextureBudget(
            config->max_texture_mb, error)) {
        SetError(error);
        return -1;
    }
    if (!IsKnownMode(config->mode)) {
        SetError("invalid denoise mode");
        return -1;
    }

    Settings next;
    next.enabled = config->enabled != 0;
    next.mode = config->mode;
    next.backend = config->backend;
    next.maxTextureMb = config->max_texture_mb;
    next.debugLog = config->debug_log != 0;

    if (!GlConfigInternal::ResolveChain(
            config->chain, next.chain, error)) {
        SetError(error);
        return -1;
    }

    if (next.enabled && next.chain.empty() && next.mode == GL_DENOISE_OFF) {
        SetError("denoise enabled without a mode or chain");
        return -1;
    }

    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_settings = next;
    }
    GlSetDebugEnabled(next.debugLog);
    g_lastError.clear();
    return 0;
}

int GlDenoiseGetConfig(GlDenoiseConfig* out)
{
    const int expectedSize = static_cast<int>(sizeof(GlDenoiseConfig));
    if (out == nullptr ||
        (out->struct_size != 0 && out->struct_size < expectedSize)) {
        SetError("invalid denoise config output");
        return -1;
    }

    Settings settings;
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        settings = g_settings;
    }

    thread_local std::string chain;
    chain = GlConfigInternal::JoinChain(settings.chain);

    out->struct_size = expectedSize;
    out->enabled = settings.enabled ? 1 : 0;
    out->mode = settings.mode;
    out->chain = chain.c_str();
    out->backend = settings.backend;
    out->max_texture_mb = settings.maxTextureMb;
    out->debug_log = settings.debugLog ? 1 : 0;
    g_lastError.clear();
    return 0;
}

void GlDenoiseResetConfig(void)
{
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_settings = Settings{};
    }
    GlSetDebugEnabled(false);
    g_lastError.clear();
}

bool GlDenoiseIsAvailable(void)
{
    if (!GlGpuEnabled())
        return false;
    const char* const required[] = { kMedianShader, kMeanShader, kModeShader };
    for (const char* shader : required) {
        if (!Anime4KPipeline::HasShader(shader)) {
            SetError(std::string("missing denoise shader: ") + shader);
            return false;
        }
    }
    g_lastError.clear();
    return true;
}

const char* GlDenoiseLastError(void)
{
    return g_lastError.c_str();
}

int GlDenoise(const unsigned char* src, int width, int height,
              unsigned char* dst)
{
    if (!GlGpuEnabled()) {
        SetError("GPU acceleration is disabled");
        return -1;
    }
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        SetError("invalid denoise arguments");
        return -1;
    }

    Settings settings;
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        settings = g_settings;
    }

    if (!settings.enabled || settings.backend == GL_GPU_BACKEND_CPU) {
        SetError("denoise is disabled");
        return -1;
    }

    std::vector<std::string> chain = settings.chain;
    if (chain.empty()) {
        const char* shader = ShaderForMode(settings.mode);
        if (shader == nullptr) {
            SetError("denoise has no shader selected");
            return -1;
        }
        chain.push_back(shader);
    }

    GlHeadlessScope context;
    if (!context.IsValid()) {
        SetError("failed to initialize headless OpenGL context");
        return -1;
    }
    if (!GlHeadlessSupportsGL33()) {
        SetError("denoise requires OpenGL 3.3");
        return -1;
    }

    const int result = Anime4KPipeline::Filter(
        chain, src, width, height, dst, settings.maxTextureMb);
    if (result != 0) {
        CopyPipelineError();
        return result;
    }
    g_lastError.clear();
    return 0;
}

} // namespace ImageGL
