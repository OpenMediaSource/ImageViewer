#include "glpostprocess.h"
#include "anime4k_pipeline.h"
#include "glconfig_internal.h"
#include "glheadless.h"
#include "gl_debug.h"
#include "perfstat.h"

#include <mutex>
#include <string>
#include <vector>

namespace ImageGL
{

namespace {

constexpr const char* kDenoiseShaders[] = {
    "Anime4K_Denoise_Bilateral_Median.glsl",
    "Anime4K_Denoise_Bilateral_Mean.glsl",
    "Anime4K_Denoise_Bilateral_Mode.glsl"
};
constexpr const char* kSharpenOriginal =
    "Anime4K_Deblur_Original.glsl";
constexpr const char* kSharpenDog =
    "Anime4K_Deblur_DoG.glsl";
constexpr const char* kProcessShaders[] = {
    nullptr,
    "process/default-code.frag",
    "process/crt-screen.frag",
    "process/gaussian-blur.frag",
    "process/bloom.frag",
    "process/grayscale.frag",
    "process/box-blur.frag",
    "process/convolution.frag",
    "process/noise-remover.frag",
    "process/rgba.frag",
    "process/cartoon.frag",
    "process/emboss-white.frag",
    "process/bump.frag",
    "process/motion-blur.frag",
    "process/radial-blur.frag",
    "process/vignette.frag",
    "process/sepia.frag",
    "process/inversion.frag",
    "process/fish-eye.frag",
    "process/barrel.frag",
    "process/anti-fish-eye.frag",
    "process/outlines_white.frag",
    "process/comic.frag",
    "process/simple_cartoon.frag",
    "process/monochrome-palette.frag",
    "process/cga-palette.frag",
    "process/ega-palette.frag",
    "process/vga-palette.frag"
};

struct Settings
{
    bool enabled = false;
    GlDenoiseMode denoise = GL_DENOISE_OFF;
    GlSharpenMode sharpen = GL_SHARPEN_OFF;
    GlProcessMode process = GL_PROCESS_OFF;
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
    GlLog("[VideoPost] %s\n", error.c_str());
}

void CopyPipelineError()
{
    g_lastError = Anime4KPipeline::LastError();
}

bool IsKnownDenoiseMode(GlDenoiseMode mode)
{
    return mode == GL_DENOISE_OFF ||
           mode == GL_DENOISE_BILATERAL_MEDIAN ||
           mode == GL_DENOISE_BILATERAL_MEAN ||
           mode == GL_DENOISE_BILATERAL_MODE;
}

bool IsKnownSharpenMode(GlSharpenMode mode)
{
    return mode == GL_SHARPEN_OFF ||
           mode == GL_SHARPEN_DEBLUR_ORIGINAL ||
           mode == GL_SHARPEN_DEBLUR_DOG;
}

bool IsKnownProcessMode(GlProcessMode mode)
{
    const int value = static_cast<int>(mode);
    return value >= 0 &&
           value < static_cast<int>(sizeof(kProcessShaders) /
                                    sizeof(kProcessShaders[0]));
}

const char* DenoiseShader(GlDenoiseMode mode)
{
    switch (mode) {
    case GL_DENOISE_BILATERAL_MEDIAN:
        return kDenoiseShaders[0];
    case GL_DENOISE_BILATERAL_MEAN:
        return kDenoiseShaders[1];
    case GL_DENOISE_BILATERAL_MODE:
        return kDenoiseShaders[2];
    case GL_DENOISE_OFF:
        break;
    }
    return nullptr;
}

const char* SharpenShader(GlSharpenMode mode)
{
    switch (mode) {
    case GL_SHARPEN_DEBLUR_ORIGINAL:
        return kSharpenOriginal;
    case GL_SHARPEN_DEBLUR_DOG:
        return kSharpenDog;
    case GL_SHARPEN_OFF:
        break;
    }
    return nullptr;
}

const char* ProcessShader(GlProcessMode mode)
{
    if (!IsKnownProcessMode(mode)) {
        return nullptr;
    }
    return kProcessShaders[static_cast<int>(mode)];
}

bool HasStage(const Settings& settings)
{
    return !settings.chain.empty() ||
           settings.denoise != GL_DENOISE_OFF ||
           settings.sharpen != GL_SHARPEN_OFF ||
           settings.process != GL_PROCESS_OFF;
}

} // namespace

int GlVideoPostProcessConfigure(const GlVideoPostConfig* config)
{
    const int expectedSize = static_cast<int>(sizeof(GlVideoPostConfig));
    if (config == nullptr) {
        SetError("invalid video post-process config");
        return -1;
    }

    std::string error;
    if (!GlConfigInternal::ValidateStructSize(
            config->struct_size, expectedSize, error)) {
        SetError("unsupported video post-process config struct size");
        return -1;
    }
    if (!GlConfigInternal::IsKnownBackend(config->backend)) {
        SetError("invalid video post-process backend");
        return -1;
    }
    if (!GlConfigInternal::ValidateTextureBudget(
            config->max_texture_mb, error)) {
        SetError(error);
        return -1;
    }
    if (!IsKnownDenoiseMode(config->denoise)) {
        SetError("invalid video post-process denoise mode");
        return -1;
    }
    if (!IsKnownSharpenMode(config->sharpen)) {
        SetError("invalid video post-process sharpen mode");
        return -1;
    }
    if (!IsKnownProcessMode(config->process)) {
        SetError("invalid video post-process process shader");
        return -1;
    }

    Settings next;
    next.enabled = config->enabled != 0;
    next.denoise = config->denoise;
    next.sharpen = config->sharpen;
    next.process = config->process;
    next.backend = config->backend;
    next.maxTextureMb = config->max_texture_mb;
    next.debugLog = config->debug_log != 0;

    if (!GlConfigInternal::ResolveChain(
            config->chain, next.chain, error)) {
        SetError(error);
        return -1;
    }

    if (next.enabled && !HasStage(next)) {
        SetError("video post-process enabled without any stage");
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

int GlVideoPostProcessGetConfig(GlVideoPostConfig* out)
{
    const int expectedSize = static_cast<int>(sizeof(GlVideoPostConfig));
    if (out == nullptr ||
        (out->struct_size != 0 && out->struct_size < expectedSize)) {
        SetError("invalid video post-process config output");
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
    out->denoise = settings.denoise;
    out->sharpen = settings.sharpen;
    out->process = settings.process;
    out->chain = chain.c_str();
    out->backend = settings.backend;
    out->max_texture_mb = settings.maxTextureMb;
    out->debug_log = settings.debugLog ? 1 : 0;
    g_lastError.clear();
    return 0;
}

void GlVideoPostProcessResetConfig(void)
{
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_settings = Settings{};
    }
    GlSetDebugEnabled(false);
    g_lastError.clear();
}

bool GlVideoPostProcessIsAvailable(void)
{
    if (!GlGpuEnabled())
        return false;
    for (const char* shader : kDenoiseShaders) {
        if (!Anime4KPipeline::HasShader(shader)) {
            SetError(std::string("missing denoise shader: ") + shader);
            return false;
        }
    }
    if (!Anime4KPipeline::HasShader(kSharpenOriginal) ||
        !Anime4KPipeline::HasShader(kSharpenDog)) {
        SetError("missing deblur shader");
        return false;
    }
    for (size_t i = 1; i < sizeof(kProcessShaders) / sizeof(kProcessShaders[0]);
         ++i) {
        if (!Anime4KPipeline::HasProcessShader(kProcessShaders[i])) {
            SetError(std::string("missing process shader: ") +
                     kProcessShaders[i]);
            return false;
        }
    }
    g_lastError.clear();
    return true;
}

const char* GlVideoPostProcessLastError(void)
{
    return g_lastError.c_str();
}

int GlVideoPostProcess(const unsigned char* src, int width, int height,
                       unsigned char* dst)
{
    if (!GlGpuEnabled()) {
        SetError("GPU acceleration is disabled");
        return -1;
    }
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        SetError("invalid video post-process arguments");
        return -1;
    }

    Settings settings;
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        settings = g_settings;
    }

    if (!settings.enabled || settings.backend == GL_GPU_BACKEND_CPU) {
        SetError("video post-process is disabled");
        return -1;
    }
    ImageUtils::ScopedTimer perfTotal("post.total");

    std::vector<std::string> chain = settings.chain;
    const char* processShader = settings.chain.empty()
        ? ProcessShader(settings.process) : nullptr;
    if (chain.empty()) {
        if (const char* shader = DenoiseShader(settings.denoise)) {
            chain.push_back(shader);
        }
        if (const char* shader = SharpenShader(settings.sharpen)) {
            chain.push_back(shader);
        }
    }
    if (chain.empty() && processShader == nullptr) {
        SetError("video post-process has no shader selected");
        return -1;
    }

    GlHeadlessScope context;
    if (!context.IsValid()) {
        SetError("failed to initialize headless OpenGL context");
        return -1;
    }
    if (!GlHeadlessSupportsGL33()) {
        SetError("video post-process requires OpenGL 3.3");
        return -1;
    }

    std::vector<unsigned char> intermediate;
    unsigned char* chainDst = dst;
    if (!chain.empty() && processShader != nullptr) {
        intermediate.resize(static_cast<size_t>(width) *
                            static_cast<size_t>(height) * 4);
        chainDst = intermediate.data();
    }

    if (!chain.empty()) {
        const int result = Anime4KPipeline::Filter(
            chain, src, width, height, chainDst, settings.maxTextureMb);
        if (result != 0) {
            CopyPipelineError();
            return result;
        }
    }

    if (processShader != nullptr) {
        const unsigned char* processSrc =
            chain.empty() ? src : chainDst;
        const int result = Anime4KPipeline::Process(
            processShader, processSrc, width, height, dst,
            settings.maxTextureMb);
        if (result != 0) {
            CopyPipelineError();
            return result;
        }
    }

    g_lastError.clear();
    return 0;
}

} // namespace ImageGL
