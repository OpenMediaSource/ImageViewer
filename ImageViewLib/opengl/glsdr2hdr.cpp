#include "glsdr2hdr.h"
#include "glbackend.h"
#include "glformattrans.h"
#include "glheadless.h"
#include "glrender.h"
#include "shaderloader.h"
#include "shaders_string.h"
#include "imageformat.h"
#include "gl_debug.h"

#include <glad/glad.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

namespace ImageGL
{

namespace
{

std::mutex g_configMutex;
thread_local std::string g_lastError;

GlSdr2HdrConfig MakeDefaultConfig()
{
    GlSdr2HdrConfig config{};
    config.struct_size = static_cast<int>(sizeof(GlSdr2HdrConfig));
    config.enabled = 1;
    config.sdr_white_nits = 100.0f;
    config.diffuse_white_nits = 203.0f;
    config.peak_nits = 1000.0f;
    config.highlight_knee = 0.9f;
    config.highlight_gamma = 2.0f;
    return config;
}

GlSdr2HdrConfig g_config = MakeDefaultConfig();

void SetError(const std::string& error)
{
    g_lastError = error;
    GlLog("[HDR] %s\n", error.c_str());
}

bool ValidateConfig(const GlSdr2HdrConfig& config, std::string& error)
{
    if (config.struct_size != 0 &&
        config.struct_size < static_cast<int>(sizeof(GlSdr2HdrConfig))) {
        error = "unsupported HDR config struct size";
        return false;
    }
    if (!std::isfinite(config.sdr_white_nits) ||
        !std::isfinite(config.diffuse_white_nits) ||
        !std::isfinite(config.peak_nits) ||
        !std::isfinite(config.highlight_knee) ||
        !std::isfinite(config.highlight_gamma)) {
        error = "invalid HDR numeric parameter";
        return false;
    }
    if (config.sdr_white_nits <= 0.0f ||
        config.diffuse_white_nits <= 0.0f ||
        config.peak_nits <= 0.0f ||
        config.peak_nits > 10000.0f ||
        config.diffuse_white_nits > config.peak_nits) {
        error = "invalid HDR luminance range";
        return false;
    }
    if (config.highlight_knee <= 0.0f ||
        config.highlight_knee >= 1.0f) {
        error = "invalid HDR highlight knee";
        return false;
    }
    if (config.highlight_gamma <= 0.0f) {
        error = "invalid HDR highlight gamma";
        return false;
    }
    return true;
}

GlSdr2HdrConfig GetConfig()
{
    std::lock_guard<std::mutex> lock(g_configMutex);
    return g_config;
}

bool EnsureAvailable()
{
    GlHeadlessScope context;
    if (!context.IsValid()) {
        SetError("failed to initialize headless OpenGL context");
        return false;
    }
    if (!GlHeadlessSupportsGL33()) {
        SetError("OpenGL 3.3 is required for HDR conversion");
        return false;
    }

    GlStateGuard state(1);
    ShaderLoader shader(default_content, sdr2hdr_pq10_content);
    if (!shader.IsValid()) {
        SetError("failed to compile HDR conversion shader");
        return false;
    }
    return true;
}

} // namespace

int GlSdr2HdrConfigure(const GlSdr2HdrConfig* config)
{
    if (config == nullptr) {
        SetError("invalid HDR config");
        return -1;
    }

    GlSdr2HdrConfig next = *config;
    std::string error;
    if (!ValidateConfig(next, error)) {
        SetError(error);
        return -1;
    }

    next.struct_size = static_cast<int>(sizeof(GlSdr2HdrConfig));
    {
        std::lock_guard<std::mutex> lock(g_configMutex);
        g_config = next;
    }
    g_lastError.clear();
    return 0;
}

int GlSdr2HdrGetConfig(GlSdr2HdrConfig* out)
{
    if (out == nullptr ||
        (out->struct_size != 0 &&
         out->struct_size < static_cast<int>(sizeof(GlSdr2HdrConfig)))) {
        SetError("invalid HDR config output");
        return -1;
    }

    const GlSdr2HdrConfig config = GetConfig();
    out->struct_size = static_cast<int>(sizeof(GlSdr2HdrConfig));
    out->enabled = config.enabled;
    out->sdr_white_nits = config.sdr_white_nits;
    out->diffuse_white_nits = config.diffuse_white_nits;
    out->peak_nits = config.peak_nits;
    out->highlight_knee = config.highlight_knee;
    out->highlight_gamma = config.highlight_gamma;
    g_lastError.clear();
    return 0;
}

void GlSdr2HdrResetConfig(void)
{
    {
        std::lock_guard<std::mutex> lock(g_configMutex);
        g_config = MakeDefaultConfig();
    }
    g_lastError.clear();
}

bool GlSdr2HdrIsAvailable(void)
{
    if (!GlGpuEnabled())
        return false;
    if (!EnsureAvailable()) {
        return false;
    }
    g_lastError.clear();
    return true;
}

const char* GlSdr2HdrLastError(void)
{
    return g_lastError.c_str();
}

size_t GlSdr2HdrConvertOutputSize(int width, int height)
{
    if (width <= 0 || height <= 0) {
        return 0;
    }
    const size_t pixels =
        static_cast<size_t>(width) * static_cast<size_t>(height);
    return pixels * 3 * sizeof(uint16_t);
}

int GlSdr2HdrConvert(const unsigned char* src, int srcFormat,
                 int width, int height, unsigned char* dst)
{
    if (!GlGpuEnabled()) {
        SetError("GPU acceleration is disabled");
        return -1;
    }
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        SetError("invalid HDR conversion arguments");
        return -1;
    }

    const GlSdr2HdrConfig config = GetConfig();
    if (config.enabled == 0) {
        SetError("HDR conversion is disabled");
        return -1;
    }

    std::vector<unsigned char> converted;
    const unsigned char* rgbaSrc = src;
    bool sourceIsRgba = (srcFormat == Format::IMAGE_FORMAT_RGBA);
    const bool sourceIsRgb = (srcFormat == Format::IMAGE_FORMAT_RGB24);

    if (!sourceIsRgba && !sourceIsRgb) {
        const size_t rgbaSize =
            static_cast<size_t>(width) *
            static_cast<size_t>(height) * 4;
        converted.resize(rgbaSize);
        if (GlFormatConvert(src, srcFormat, width, height,
                            converted.data(), Format::IMAGE_FORMAT_RGBA) != 0) {
            std::string error = "source format conversion failed";
            const char* detail = GlFormatLastError();
            if (detail != nullptr && detail[0] != '\0') {
                error += ": ";
                error += detail;
            }
            SetError(error);
            return -1;
        }
        rgbaSrc = converted.data();
        sourceIsRgba = true;
    }

    GlHeadlessScope context;
    if (!context.IsValid()) {
        SetError("failed to initialize headless OpenGL context");
        return -1;
    }
    if (!GlHeadlessSupportsGL33()) {
        SetError("OpenGL 3.3 is required for HDR conversion");
        return -1;
    }

    GlStateGuard state(1);

    GlTexture input;
    std::string error;
    const GLint inputInternal = sourceIsRgba ? GL_SRGB8_ALPHA8 : GL_SRGB8;
    const GLenum inputFormat = sourceIsRgba ? GL_RGBA : GL_RGB;
    if (!input.Create(width, height, inputInternal, inputFormat,
                      GL_UNSIGNED_BYTE, rgbaSrc, true, &error)) {
        SetError("failed to upload HDR source: " + error);
        return -1;
    }

    GlTexture output;
    if (!output.Create(width, height, GL_RGBA16UI, GL_RGBA_INTEGER,
                       GL_UNSIGNED_SHORT, nullptr, true, &error)) {
        SetError("failed to create HDR output texture: " + error);
        return -1;
    }

    GlFramebuffer framebuffer;
    if (!framebuffer.Attach(output.id(), &error)) {
        SetError("failed to create HDR framebuffer: " + error);
        return -1;
    }

    ShaderLoader shader(default_content, sdr2hdr_pq10_content);
    if (!shader.IsValid()) {
        SetError("failed to compile HDR conversion shader");
        return -1;
    }

    GlFullscreenQuad quad;
    if (!quad.Create(&error)) {
        SetError("failed to create HDR fullscreen quad: " + error);
        return -1;
    }

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_DITHER);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    framebuffer.Bind();
    glViewport(0, 0, width, height);
    const GLuint clearValue[4] = { 0, 0, 0, 0 };
    glClearBufferuiv(GL_COLOR, 0, clearValue);
    glReadBuffer(GL_COLOR_ATTACHMENT0);

    while (glGetError() != GL_NO_ERROR) {
    }

    shader.Use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, input.id());
    shader.SetInt("display", 0);
    shader.SetFloat("uSdrWhiteNits", config.sdr_white_nits);
    shader.SetFloat("uDiffuseWhiteNits", config.diffuse_white_nits);
    shader.SetFloat("uPeakNits", config.peak_nits);
    shader.SetFloat("uKnee", config.highlight_knee);
    shader.SetFloat("uGamma", config.highlight_gamma);
    quad.Draw();

    const size_t pixels =
        static_cast<size_t>(width) * static_cast<size_t>(height);
    std::vector<uint16_t> raw(pixels * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA_INTEGER, GL_UNSIGNED_SHORT,
                 raw.data());

    const GLenum glError = glGetError();
    if (glError != GL_NO_ERROR) {
        char message[96];
        std::snprintf(message, sizeof(message),
                      "HDR GPU readback failed (0x%X)",
                      static_cast<unsigned>(glError));
        SetError(message);
        return -1;
    }

    for (size_t i = 0; i < pixels; ++i) {
        const size_t srcOffset = i * 4;
        const size_t dstOffset = i * 6;
        for (int channel = 0; channel < 3; ++channel) {
            const uint16_t value = raw[srcOffset + channel];
            dst[dstOffset + channel * 2] =
                static_cast<unsigned char>(value & 0xFFu);
            dst[dstOffset + channel * 2 + 1] =
                static_cast<unsigned char>((value >> 8) & 0xFFu);
        }
    }

    g_lastError.clear();
    return 0;
}

} // namespace ImageGL
