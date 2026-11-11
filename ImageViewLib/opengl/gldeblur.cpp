#include "gldeblur.h"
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

constexpr const char* kOriginalShader =
    "Anime4K_Deblur_Original.glsl";
constexpr const char* kDogShader =
    "Anime4K_Deblur_DoG.glsl";

struct Settings
{
    bool enabled = false;
    GlDeblurMode mode = GL_DEBLUR_OFF;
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
    GlLog("[Deblur] %s\n", error.c_str());
}

void CopyPipelineError()
{
    g_lastError = Anime4KPipeline::LastError();
}

bool IsKnownMode(GlDeblurMode mode)
{
    return mode == GL_DEBLUR_OFF ||
           mode == GL_DEBLUR_ORIGINAL ||
           mode == GL_DEBLUR_DOG;
}

const char* ShaderForMode(GlDeblurMode mode)
{
    switch (mode) {
    case GL_DEBLUR_ORIGINAL: return kOriginalShader;
    case GL_DEBLUR_DOG:      return kDogShader;
    case GL_DEBLUR_OFF:
        break;
    }
    return nullptr;
}

} // namespace

int GlDeblurConfigure(const GlDeblurConfig* config)
{
    const int expectedSize = static_cast<int>(sizeof(GlDeblurConfig));
    if (config == nullptr) {
        SetError("invalid deblur config");
        return -1;
    }

    std::string error;
    if (!GlConfigInternal::ValidateStructSize(
            config->struct_size, expectedSize, error)) {
        SetError("unsupported deblur config struct size");
        return -1;
    }
    if (!GlConfigInternal::IsKnownBackend(config->backend)) {
        SetError("invalid deblur backend");
        return -1;
    }
    if (!GlConfigInternal::ValidateTextureBudget(
            config->max_texture_mb, error)) {
        SetError(error);
        return -1;
    }
    if (!IsKnownMode(config->mode)) {
        SetError("invalid deblur mode");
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

    if (next.enabled && next.chain.empty() && next.mode == GL_DEBLUR_OFF) {
        SetError("deblur enabled without a mode or chain");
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

int GlDeblurGetConfig(GlDeblurConfig* out)
{
    const int expectedSize = static_cast<int>(sizeof(GlDeblurConfig));
    if (out == nullptr ||
        (out->struct_size != 0 && out->struct_size < expectedSize)) {
        SetError("invalid deblur config output");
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

void GlDeblurResetConfig(void)
{
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_settings = Settings{};
    }
    GlSetDebugEnabled(false);
    g_lastError.clear();
}

bool GlDeblurIsAvailable(void)
{
    if (!GlGpuEnabled())
        return false;
    const char* const required[] = { kOriginalShader, kDogShader };
    for (const char* shader : required) {
        if (!Anime4KPipeline::HasShader(shader)) {
            SetError(std::string("missing deblur shader: ") + shader);
            return false;
        }
    }
    g_lastError.clear();
    return true;
}

const char* GlDeblurLastError(void)
{
    return g_lastError.c_str();
}

int GlDeblur(const unsigned char* src, int width, int height,
             unsigned char* dst)
{
    if (!GlGpuEnabled()) {
        SetError("GPU acceleration is disabled");
        return -1;
    }
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        SetError("invalid deblur arguments");
        return -1;
    }

    Settings settings;
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        settings = g_settings;
    }

    if (!settings.enabled || settings.backend == GL_GPU_BACKEND_CPU) {
        SetError("deblur is disabled");
        return -1;
    }

    std::vector<std::string> chain = settings.chain;
    if (chain.empty()) {
        const char* shader = ShaderForMode(settings.mode);
        if (shader == nullptr) {
            SetError("deblur has no shader selected");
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
        SetError("deblur requires OpenGL 3.3");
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
