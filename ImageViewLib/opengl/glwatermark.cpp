#include "glwatermark.h"

#include "anime4k_pipeline.h"
#include "glconfig_internal.h"
#include "glheadless.h"
#include "gl_debug.h"
#include "watermark_text.h"

#include <cmath>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

namespace ImageGL
{

namespace {

constexpr const char* kWatermarkShader = "process/watermark.frag";

struct Settings
{
    bool enabled = false;
    int fontPixelHeight = 64;
    float color[3] = { 1.0f, 1.0f, 1.0f };
    float opacity = 0.35f;
    float centerX = 0.5f;
    float centerY = 0.5f;
    float height = 0.15f;
    float rotationDegrees = -30.0f;
    int tile = 0;
    float tileSpacing = 0.25f;
    std::string text;
    std::shared_ptr<const WatermarkTextBitmap> bitmap;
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
    GlLog("[Watermark] %s\n", error.c_str());
}

void CopyPipelineError()
{
    g_lastError = Anime4KPipeline::LastError();
}

bool IsValidColor(const float color[3])
{
    for (int i = 0; i < 3; ++i) {
        if (!std::isfinite(color[i]) || color[i] < 0.0f || color[i] > 1.0f)
            return false;
    }
    return true;
}

} // namespace

int GlWatermarkConfigure(const GlWatermarkConfig* config)
{
    const int expectedSize = static_cast<int>(sizeof(GlWatermarkConfig));
    if (config == nullptr) {
        SetError("invalid watermark config");
        return -1;
    }

    std::string error;
    if (!GlConfigInternal::ValidateStructSize(
            config->struct_size, expectedSize, error)) {
        SetError("unsupported watermark config struct size");
        return -1;
    }
    if (!GlConfigInternal::IsKnownBackend(config->backend)) {
        SetError("invalid watermark backend");
        return -1;
    }
    if (!GlConfigInternal::ValidateTextureBudget(
            config->max_texture_mb, error)) {
        SetError(error);
        return -1;
    }

    Settings next;
    next.enabled = config->enabled != 0;
    next.backend = config->backend;
    next.maxTextureMb = config->max_texture_mb;
    next.debugLog = config->debug_log != 0;
    if (config->text != nullptr)
        next.text = config->text;

    if (next.enabled) {
        if (next.text.empty()) {
            SetError("watermark enabled without text");
            return -1;
        }

        const int fontPixelHeight = config->font_pixel_height == 0
            ? 64 : config->font_pixel_height;
        if (fontPixelHeight < 8 || fontPixelHeight > 512) {
            SetError("watermark font height must be between 8 and 512");
            return -1;
        }
        if (!IsValidColor(config->color)) {
            SetError("invalid watermark color");
            return -1;
        }
        if (!std::isfinite(config->opacity) ||
            config->opacity <= 0.0f || config->opacity > 1.0f) {
            SetError("watermark opacity must be in (0, 1]");
            return -1;
        }
        if (!std::isfinite(config->center_x) ||
            !std::isfinite(config->center_y) ||
            config->center_x < 0.0f || config->center_x > 1.0f ||
            config->center_y < 0.0f || config->center_y > 1.0f) {
            SetError("watermark center must be in [0, 1]");
            return -1;
        }
        if (!std::isfinite(config->height) ||
            config->height <= 0.0f || config->height > 1.0f) {
            SetError("watermark height must be in (0, 1]");
            return -1;
        }
        if (!std::isfinite(config->rotation_degrees)) {
            SetError("invalid watermark rotation");
            return -1;
        }
        if (config->tile != 0 && config->tile != 1) {
            SetError("invalid watermark tile flag");
            return -1;
        }
        if (!std::isfinite(config->tile_spacing) ||
            config->tile_spacing < 0.0f) {
            SetError("invalid watermark tile spacing");
            return -1;
        }

        WatermarkTextBitmap bitmap;
        if (!BuildWatermarkTextBitmap(next.text, fontPixelHeight,
                                      bitmap, error)) {
            SetError(error);
            return -1;
        }

        next.fontPixelHeight = fontPixelHeight;
        next.color[0] = config->color[0];
        next.color[1] = config->color[1];
        next.color[2] = config->color[2];
        next.opacity = config->opacity;
        next.centerX = config->center_x;
        next.centerY = config->center_y;
        next.height = config->height;
        next.rotationDegrees = config->rotation_degrees;
        next.tile = config->tile;
        next.tileSpacing = config->tile_spacing;
        next.bitmap = std::make_shared<const WatermarkTextBitmap>(
            std::move(bitmap));
    }

    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_settings = next;
    }
    GlSetDebugEnabled(next.debugLog);
    g_lastError.clear();
    return 0;
}

int GlWatermarkGetConfig(GlWatermarkConfig* out)
{
    const int expectedSize = static_cast<int>(sizeof(GlWatermarkConfig));
    if (out == nullptr ||
        (out->struct_size != 0 && out->struct_size < expectedSize)) {
        SetError("invalid watermark config output");
        return -1;
    }

    Settings settings;
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        settings = g_settings;
    }

    thread_local std::string text;
    text = settings.text;

    out->struct_size = expectedSize;
    out->enabled = settings.enabled ? 1 : 0;
    out->text = text.c_str();
    out->font_pixel_height = settings.fontPixelHeight;
    out->color[0] = settings.color[0];
    out->color[1] = settings.color[1];
    out->color[2] = settings.color[2];
    out->opacity = settings.opacity;
    out->center_x = settings.centerX;
    out->center_y = settings.centerY;
    out->height = settings.height;
    out->rotation_degrees = settings.rotationDegrees;
    out->tile = settings.tile;
    out->tile_spacing = settings.tileSpacing;
    out->backend = settings.backend;
    out->max_texture_mb = settings.maxTextureMb;
    out->debug_log = settings.debugLog ? 1 : 0;
    g_lastError.clear();
    return 0;
}

void GlWatermarkResetConfig(void)
{
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_settings = Settings{};
    }
    GlSetDebugEnabled(false);
    g_lastError.clear();
}

bool GlWatermarkIsAvailable(void)
{
    if (!GlGpuEnabled())
        return false;
    if (!Anime4KPipeline::HasProcessShader(kWatermarkShader)) {
        SetError(std::string("missing watermark shader: ") + kWatermarkShader);
        return false;
    }
    g_lastError.clear();
    return true;
}

const char* GlWatermarkLastError(void)
{
    return g_lastError.c_str();
}

int GlWatermark(const unsigned char* src, int width, int height,
                unsigned char* dst)
{
    if (!GlGpuEnabled()) {
        SetError("GPU acceleration is disabled");
        return -1;
    }
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        SetError("invalid watermark arguments");
        return -1;
    }

    Settings settings;
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        settings = g_settings;
    }

    if (!settings.enabled || settings.backend == GL_GPU_BACKEND_CPU) {
        SetError("watermark is disabled");
        return -1;
    }
    if (!settings.bitmap || settings.bitmap->rgba.empty()) {
        SetError("watermark text bitmap is missing");
        return -1;
    }

    Anime4KPipeline::ProcessOverlay overlay;
    overlay.overlay_rgba = settings.bitmap->rgba.data();
    overlay.overlay_width = settings.bitmap->width;
    overlay.overlay_height = settings.bitmap->height;
    overlay.overlay_color[0] = settings.color[0];
    overlay.overlay_color[1] = settings.color[1];
    overlay.overlay_color[2] = settings.color[2];
    overlay.overlay_opacity = settings.opacity;
    overlay.overlay_center_x = settings.centerX;
    overlay.overlay_center_y = settings.centerY;
    overlay.overlay_height_fraction = settings.height;
    overlay.overlay_rotation_degrees = settings.rotationDegrees;
    overlay.overlay_tile = settings.tile;
    overlay.overlay_tile_spacing = settings.tileSpacing;

    GlHeadlessScope context;
    if (!context.IsValid()) {
        SetError("failed to initialize headless OpenGL context");
        return -1;
    }
    if (!GlHeadlessSupportsGL33()) {
        SetError("watermark requires OpenGL 3.3");
        return -1;
    }

    const int result = Anime4KPipeline::Process(
        kWatermarkShader, src, width, height, dst,
        settings.maxTextureMb, &overlay);
    if (result != 0) {
        CopyPipelineError();
        return result;
    }
    g_lastError.clear();
    return 0;
}

} // namespace ImageGL
