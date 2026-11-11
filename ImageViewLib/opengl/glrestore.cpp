#include "glrestore.h"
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

constexpr const char* kClampShader =
    "Anime4K_Clamp_Highlights.glsl";
constexpr const char* kCnnMShader =
    "Anime4K_Restore_CNN_M.glsl";
constexpr const char* kCnnLShader =
    "Anime4K_Restore_CNN_L.glsl";
constexpr const char* kCnnVlShader =
    "Anime4K_Restore_CNN_VL.glsl";
constexpr const char* kCnnSoftMShader =
    "Anime4K_Restore_CNN_Soft_M.glsl";
constexpr const char* kCnnSoftVlShader =
    "Anime4K_Restore_CNN_Soft_VL.glsl";
constexpr const char* kGanUlShader =
    "Anime4K_Restore_GAN_UL.glsl";

struct Settings
{
    bool enabled = false;
    GlRestoreMode mode = GL_RESTORE_OFF;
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
    GlLog("[Restore] %s\n", error.c_str());
}

void CopyPipelineError()
{
    g_lastError = Anime4KPipeline::LastError();
}

bool IsKnownMode(GlRestoreMode mode)
{
    return mode == GL_RESTORE_OFF ||
           mode == GL_RESTORE_CNN_M ||
           mode == GL_RESTORE_CNN_L ||
           mode == GL_RESTORE_CNN_VL ||
           mode == GL_RESTORE_CNN_SOFT_M ||
           mode == GL_RESTORE_CNN_SOFT_VL ||
           mode == GL_RESTORE_GAN_UL;
}

const char* ShaderForMode(GlRestoreMode mode)
{
    switch (mode) {
    case GL_RESTORE_CNN_M:      return kCnnMShader;
    case GL_RESTORE_CNN_L:      return kCnnLShader;
    case GL_RESTORE_CNN_VL:     return kCnnVlShader;
    case GL_RESTORE_CNN_SOFT_M: return kCnnSoftMShader;
    case GL_RESTORE_CNN_SOFT_VL:return kCnnSoftVlShader;
    case GL_RESTORE_GAN_UL:     return kGanUlShader;
    case GL_RESTORE_OFF:
        break;
    }
    return nullptr;
}

// Upstream Anime4K presets run Clamp_Highlights before every restore pass
// to avoid ringing artifacts, so the default mode chain does the same.
void BuildModeChain(GlRestoreMode mode, std::vector<std::string>& chain)
{
    chain.push_back(kClampShader);
    chain.push_back(ShaderForMode(mode));
}

} // namespace

int GlRestoreConfigure(const GlRestoreConfig* config)
{
    const int expectedSize = static_cast<int>(sizeof(GlRestoreConfig));
    if (config == nullptr) {
        SetError("invalid restore config");
        return -1;
    }

    std::string error;
    if (!GlConfigInternal::ValidateStructSize(
            config->struct_size, expectedSize, error)) {
        SetError("unsupported restore config struct size");
        return -1;
    }
    if (!GlConfigInternal::IsKnownBackend(config->backend)) {
        SetError("invalid restore backend");
        return -1;
    }
    if (!GlConfigInternal::ValidateTextureBudget(
            config->max_texture_mb, error)) {
        SetError(error);
        return -1;
    }
    if (!IsKnownMode(config->mode)) {
        SetError("invalid restore mode");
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

    if (next.enabled && next.chain.empty() && next.mode == GL_RESTORE_OFF) {
        SetError("restore enabled without a mode or chain");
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

int GlRestoreGetConfig(GlRestoreConfig* out)
{
    const int expectedSize = static_cast<int>(sizeof(GlRestoreConfig));
    if (out == nullptr ||
        (out->struct_size != 0 && out->struct_size < expectedSize)) {
        SetError("invalid restore config output");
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

void GlRestoreResetConfig(void)
{
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_settings = Settings{};
    }
    GlSetDebugEnabled(false);
    g_lastError.clear();
}

bool GlRestoreIsAvailable(void)
{
    if (!GlGpuEnabled())
        return false;
    const char* const required[] = {
        kClampShader,
        kCnnMShader, kCnnLShader, kCnnVlShader,
        kCnnSoftMShader, kCnnSoftVlShader, kGanUlShader
    };
    for (const char* shader : required) {
        if (!Anime4KPipeline::HasShader(shader)) {
            SetError(std::string("missing restore shader: ") + shader);
            return false;
        }
    }
    g_lastError.clear();
    return true;
}

const char* GlRestoreLastError(void)
{
    return g_lastError.c_str();
}

int GlRestore(const unsigned char* src, int width, int height,
              unsigned char* dst)
{
    if (!GlGpuEnabled()) {
        SetError("GPU acceleration is disabled");
        return -1;
    }
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        SetError("invalid restore arguments");
        return -1;
    }

    Settings settings;
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        settings = g_settings;
    }

    if (!settings.enabled || settings.backend == GL_GPU_BACKEND_CPU) {
        SetError("restore is disabled");
        return -1;
    }

    std::vector<std::string> chain = settings.chain;
    if (chain.empty()) {
        if (settings.mode == GL_RESTORE_OFF) {
            SetError("restore has no mode selected");
            return -1;
        }
        BuildModeChain(settings.mode, chain);
    }

    GlHeadlessScope context;
    if (!context.IsValid()) {
        SetError("failed to initialize headless OpenGL context");
        return -1;
    }
    if (!GlHeadlessSupportsGL33()) {
        SetError("restore requires OpenGL 3.3");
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
