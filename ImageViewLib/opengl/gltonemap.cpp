#include "gltonemap.h"
#include "glbackend.h"
#include "glheadless.h"
#include "glrender.h"
#include "shaderloader.h"
#include "shaders_string.h"
#include "gl_debug.h"

#include <glad/glad.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace ImageGL
{

namespace
{

// PQ (SMPTE ST 2084) constants.  Keep in sync with imagehdrtonemap.cpp.
const float kPqM1 = 2610.0f / 16384.0f;
const float kPqM2 = 2523.0f / 32.0f;
const float kPqC1 = 3424.0f / 4096.0f;
const float kPqC2 = 2413.0f / 128.0f;
const float kPqC3 = 2392.0f / 128.0f;

// BT.2020 / BT.709 luma coefficients.
const float kLuma2020R = 0.2627f;
const float kLuma2020G = 0.6780f;
const float kLuma2020B = 0.0593f;
const float kLuma709R = 0.2126f;
const float kLuma709G = 0.7152f;
const float kLuma709B = 0.0722f;

const float kRadianceWhiteNits = 100.0f;
const float kHlgReferencePeak = 1000.0f;
const float kMaxNits = 10000.0f;

std::mutex g_configMutex;
thread_local std::string g_lastError;

GlToneMapConfig MakeDefaultConfig()
{
    GlToneMapConfig config{};
    config.struct_size = static_cast<int>(sizeof(GlToneMapConfig));
    config.enabled = 1;
    config.op = GL_TONEMAP_BT2390;
    config.target_nits = 100.0f;
    config.source_peak_nits = 0.0f;
    config.exposure = 0.0f;
    return config;
}

GlToneMapConfig g_config = MakeDefaultConfig();

void SetError(const std::string& error)
{
    g_lastError = error;
    GlLog("[ToneMap] %s\n", error.c_str());
}

bool ValidateConfig(const GlToneMapConfig& config, std::string& error)
{
    if (config.struct_size != 0 &&
        config.struct_size < static_cast<int>(sizeof(GlToneMapConfig))) {
        error = "unsupported tone map config struct size";
        return false;
    }
    if (!std::isfinite(config.target_nits) ||
        !std::isfinite(config.source_peak_nits) ||
        !std::isfinite(config.exposure)) {
        error = "invalid tone map numeric parameter";
        return false;
    }
    if (config.enabled != 0 && config.enabled != 1) {
        error = "enabled must be 0 or 1";
        return false;
    }
    if (config.op < GL_TONEMAP_BT2390 || config.op > GL_TONEMAP_NONE) {
        error = "unknown tone map operator";
        return false;
    }
    if (config.target_nits < 1.0f || config.target_nits > kMaxNits) {
        error = "target_nits must be within [1, 10000]";
        return false;
    }
    if (config.source_peak_nits < 0.0f ||
        config.source_peak_nits > kMaxNits) {
        error = "source_peak_nits must be 0 or within [1, 10000]";
        return false;
    }
    if (config.exposure < -20.0f || config.exposure > 20.0f) {
        error = "exposure must be within [-20, 20] stops";
        return false;
    }
    return true;
}

GlToneMapConfig GetConfig()
{
    std::lock_guard<std::mutex> lock(g_configMutex);
    return g_config;
}

// PQ EOTF: code value in [0, 1] -> absolute nits.
float PqDecode(float pq)
{
    const float n = std::min(std::max(pq, 0.0f), 1.0f);
    if (n <= 0.0f)
        return 0.0f;

    const float powered = std::pow(n, 1.0f / kPqM2);
    const float numerator = std::max(powered - kPqC1, 0.0f);
    const float denominator = kPqC2 - kPqC3 * powered;
    if (denominator <= 0.0f)
        return kMaxNits;

    return kMaxNits * std::pow(numerator / denominator, 1.0f / kPqM1);
}

float PixelLuma(float r, float g, float b, bool bt2020)
{
    if (bt2020)
        return kLuma2020R * r + kLuma2020G * g + kLuma2020B * b;
    return kLuma709R * r + kLuma709G * g + kLuma709B * b;
}

// Mirrors the automatic PQ peak scan in ImageHdr::ToneMapHdrToSdr(), using a
// LUT so the scan does not call pow() for every component.
float ComputePqPeak(const uint16_t* src, int width, int height, int channels,
                    size_t rowSamples, int maxSample, bool bt2020)
{
    std::vector<float> lut(static_cast<size_t>(maxSample) + 1u);
    const float invMax = 1.0f / static_cast<float>(maxSample);
    for (int i = 0; i <= maxSample; ++i)
        lut[static_cast<size_t>(i)] = PqDecode(static_cast<float>(i) * invMax);

    float maxLuma = 0.0f;
    for (int y = 0; y < height; ++y) {
        const uint16_t* row = src + static_cast<size_t>(y) * rowSamples;
        for (int x = 0; x < width; ++x) {
            const uint16_t* pixel =
                row + static_cast<size_t>(x) * static_cast<size_t>(channels);
            const float r = lut[pixel[0]];
            const float g = lut[pixel[1]];
            const float b = lut[pixel[2]];
            const float luma = PixelLuma(r, g, b, bt2020);
            if (luma > maxLuma)
                maxLuma = luma;
        }
    }
    return maxLuma;
}

float ComputeRadiancePeak(const float* src, int width, int height,
                          int channels)
{
    float maxLuma = 0.0f;
    for (int y = 0; y < height; ++y) {
        const float* row = src + static_cast<size_t>(y) * width * channels;
        for (int x = 0; x < width; ++x) {
            const float* pixel =
                row + static_cast<size_t>(x) * static_cast<size_t>(channels);
            const float r = std::max(pixel[0], 0.0f) * kRadianceWhiteNits;
            const float g = std::max(pixel[1], 0.0f) * kRadianceWhiteNits;
            const float b = std::max(pixel[2], 0.0f) * kRadianceWhiteNits;
            const float luma = PixelLuma(r, g, b, false);
            if (luma > maxLuma)
                maxLuma = luma;
        }
    }
    return maxLuma;
}

struct ToneMapPass
{
    GLint internalFormat;
    GLenum format;
    GLenum type;
    const void* data;
    float sampleScale;
    float alphaScale;
    int transfer; /* 0 = PQ, 1 = HLG, 2 = linear */
    int srcChannels;
    bool bt2020;
    float targetNits;
    float peakNits;
    float exposureGain;
    float hlgPeak;
    GlToneMapOperator op;
    int dstChannels;
};

int DrawToneMap(const ToneMapPass& pass, int width, int height,
                unsigned char* dst)
{
    GlHeadlessScope context;
    if (!context.IsValid()) {
        SetError("failed to initialize headless OpenGL context");
        return -1;
    }
    if (!GlHeadlessSupportsGL33()) {
        SetError("OpenGL 3.3 is required for tone mapping");
        return -1;
    }

    GlStateGuard state(1);

    GlTexture input;
    std::string error;
    if (!input.Create(width, height, pass.internalFormat, pass.format,
                      pass.type, pass.data, true, &error)) {
        SetError("failed to upload tone map source: " + error);
        return -1;
    }

    GlTexture output;
    if (!output.Create(width, height, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE,
                       nullptr, true, &error)) {
        SetError("failed to create tone map output texture: " + error);
        return -1;
    }

    GlFramebuffer framebuffer;
    if (!framebuffer.Attach(output.id(), &error)) {
        SetError("failed to create tone map framebuffer: " + error);
        return -1;
    }

    ShaderLoader shader(default_content, hdr_tonemap_to_sdr_content);
    if (!shader.IsValid()) {
        SetError("failed to compile tone map shader");
        return -1;
    }

    GlFullscreenQuad quad;
    if (!quad.Create(&error)) {
        SetError("failed to create tone map fullscreen quad: " + error);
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
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glReadBuffer(GL_COLOR_ATTACHMENT0);

    while (glGetError() != GL_NO_ERROR) {
    }

    shader.Use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, input.id());
    shader.SetInt("uSource", 0);
    shader.SetInt("uTransfer", pass.transfer);
    shader.SetFloat("uSampleScale", pass.sampleScale);
    shader.SetFloat("uAlphaScale", pass.alphaScale);
    shader.SetInt("uBt2020", pass.bt2020 ? 1 : 0);
    shader.SetInt("uOperator", static_cast<int>(pass.op));
    shader.SetFloat("uTargetNits", pass.targetNits);
    shader.SetFloat("uPeakNits", pass.peakNits);
    shader.SetFloat("uExposureGain", pass.exposureGain);
    shader.SetFloat("uHlgPeak", pass.hlgPeak);
    shader.SetInt("uSrcChannels", pass.srcChannels);
    quad.Draw();

    const size_t pixels =
        static_cast<size_t>(width) * static_cast<size_t>(height);
    std::vector<unsigned char> rgba(pixels * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

    const GLenum glError = glGetError();
    if (glError != GL_NO_ERROR) {
        char message[96];
        std::snprintf(message, sizeof(message),
                      "tone map GPU readback failed (0x%X)",
                      static_cast<unsigned>(glError));
        SetError(message);
        return -1;
    }

    for (size_t i = 0; i < pixels; ++i) {
        for (int channel = 0; channel < pass.dstChannels; ++channel) {
            dst[i * static_cast<size_t>(pass.dstChannels) +
                static_cast<size_t>(channel)] = rgba[i * 4u +
                static_cast<size_t>(channel)];
        }
    }

    g_lastError.clear();
    return 0;
}

} // namespace

int GlToneMapConfigure(const GlToneMapConfig* config)
{
    if (config == nullptr) {
        SetError("invalid tone map config");
        return -1;
    }

    GlToneMapConfig next = *config;
    std::string error;
    if (!ValidateConfig(next, error)) {
        SetError(error);
        return -1;
    }

    next.struct_size = static_cast<int>(sizeof(GlToneMapConfig));
    {
        std::lock_guard<std::mutex> lock(g_configMutex);
        g_config = next;
    }
    g_lastError.clear();
    return 0;
}

int GlToneMapGetConfig(GlToneMapConfig* out)
{
    if (out == nullptr ||
        (out->struct_size != 0 &&
         out->struct_size < static_cast<int>(sizeof(GlToneMapConfig)))) {
        SetError("invalid tone map config output");
        return -1;
    }

    const GlToneMapConfig config = GetConfig();
    out->struct_size = static_cast<int>(sizeof(GlToneMapConfig));
    out->enabled = config.enabled;
    out->op = config.op;
    out->target_nits = config.target_nits;
    out->source_peak_nits = config.source_peak_nits;
    out->exposure = config.exposure;
    g_lastError.clear();
    return 0;
}

void GlToneMapResetConfig(void)
{
    {
        std::lock_guard<std::mutex> lock(g_configMutex);
        g_config = MakeDefaultConfig();
    }
    g_lastError.clear();
}

bool GlToneMapIsAvailable(void)
{
    if (!GlGpuEnabled())
        return false;

    GlHeadlessScope context;
    if (!context.IsValid()) {
        SetError("failed to initialize headless OpenGL context");
        return false;
    }
    if (!GlHeadlessSupportsGL33()) {
        SetError("OpenGL 3.3 is required for tone mapping");
        return false;
    }

    GlStateGuard state(1);
    ShaderLoader shader(default_content, hdr_tonemap_to_sdr_content);
    if (!shader.IsValid()) {
        SetError("failed to compile tone map shader");
        return false;
    }

    g_lastError.clear();
    return true;
}

const char* GlToneMapLastError(void)
{
    return g_lastError.c_str();
}

size_t GlToneMapOutputSize(int width, int height, int dstChannels)
{
    if (width <= 0 || height <= 0 ||
        (dstChannels != 3 && dstChannels != 4)) {
        return 0;
    }
    return static_cast<size_t>(width) * static_cast<size_t>(height) *
           static_cast<size_t>(dstChannels);
}

int GlToneMapHdrToSdr(const uint16_t* src, int width, int height,
                      int srcChannels, int srcStride, int bitsPerChannel,
                      bool bt2020Primaries, GlToneMapTransfer transfer,
                      unsigned char* dst, int dstChannels)
{
    if (!GlGpuEnabled()) {
        SetError("GPU acceleration is disabled");
        return -1;
    }
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        SetError("invalid tone map arguments");
        return -1;
    }
    if (srcChannels != 3 && srcChannels != 4) {
        SetError("source must have 3 or 4 channels");
        return -1;
    }
    if (dstChannels != 3 && dstChannels != 4) {
        SetError("destination must have 3 or 4 channels");
        return -1;
    }
    if (bitsPerChannel < 9 || bitsPerChannel > 16) {
        SetError("bitsPerChannel must be within [9, 16]");
        return -1;
    }
    if (transfer != GL_TONEMAP_TRANSFER_PQ &&
        transfer != GL_TONEMAP_TRANSFER_HLG) {
        SetError("PQ or HLG transfer is required");
        return -1;
    }
    if (srcStride != 0 &&
        srcStride < width * srcChannels *
                        static_cast<int>(sizeof(uint16_t))) {
        SetError("srcStride is smaller than a source row");
        return -1;
    }

    const GlToneMapConfig config = GetConfig();
    if (config.enabled == 0) {
        SetError("tone mapping is disabled");
        return -1;
    }

    const int maxSample = (1 << bitsPerChannel) - 1;
    const int bytesPerRow = width * srcChannels *
                            static_cast<int>(sizeof(uint16_t));
    const size_t rowSamples = (srcStride != 0)
        ? static_cast<size_t>(srcStride) / sizeof(uint16_t)
        : static_cast<size_t>(width) * static_cast<size_t>(srcChannels);

    const uint16_t* upload = src;
    std::vector<uint16_t> packed;
    if (srcStride != 0 && srcStride != bytesPerRow) {
        packed.resize(static_cast<size_t>(width) * static_cast<size_t>(height) *
                      static_cast<size_t>(srcChannels));
        for (int y = 0; y < height; ++y) {
            std::memcpy(&packed[static_cast<size_t>(y) *
                                static_cast<size_t>(width) *
                                static_cast<size_t>(srcChannels)],
                        src + static_cast<size_t>(y) * rowSamples,
                        static_cast<size_t>(bytesPerRow));
        }
        upload = packed.data();
    }

    const float exposureGain = std::pow(2.0f, config.exposure);
    const float hlgPeak =
        (transfer == GL_TONEMAP_TRANSFER_HLG && config.source_peak_nits > 0.0f)
            ? config.source_peak_nits
            : kHlgReferencePeak;

    float peak = config.source_peak_nits;
    if (peak <= 0.0f) {
        if (transfer == GL_TONEMAP_TRANSFER_HLG) {
            // Match the CPU path: HLG auto peak is the 1000-nit reference
            // display and is not scaled by exposure.
            peak = kHlgReferencePeak;
        } else {
            const float maxLuma = ComputePqPeak(upload, width, height,
                                                srcChannels, rowSamples,
                                                maxSample, bt2020Primaries);
            peak = maxLuma * exposureGain;
        }
    } else {
        peak *= exposureGain;
    }
    peak = std::min(std::max(peak, config.target_nits), kMaxNits);

    const float invMaxSample = 1.0f / static_cast<float>(maxSample);
    const float sampleScale = 65535.0f * invMaxSample;

    ToneMapPass pass{};
    pass.internalFormat = (srcChannels == 4) ? GL_RGBA16 : GL_RGB16;
    pass.format = (srcChannels == 4) ? GL_RGBA : GL_RGB;
    pass.type = GL_UNSIGNED_SHORT;
    pass.data = upload;
    pass.sampleScale = sampleScale;
    pass.alphaScale = sampleScale;
    pass.transfer = (transfer == GL_TONEMAP_TRANSFER_PQ) ? 0 : 1;
    pass.srcChannels = srcChannels;
    pass.bt2020 = bt2020Primaries;
    pass.targetNits = config.target_nits;
    pass.peakNits = peak;
    pass.exposureGain = exposureGain;
    pass.hlgPeak = hlgPeak;
    pass.op = config.op;
    pass.dstChannels = dstChannels;
    return DrawToneMap(pass, width, height, dst);
}

int GlToneMapRadianceToSdr(const float* src, int width, int height,
                           int srcChannels, unsigned char* dst,
                           int dstChannels)
{
    if (!GlGpuEnabled()) {
        SetError("GPU acceleration is disabled");
        return -1;
    }
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        SetError("invalid tone map arguments");
        return -1;
    }
    if (srcChannels != 3 && srcChannels != 4) {
        SetError("source must have 3 or 4 channels");
        return -1;
    }
    if (dstChannels != 3 && dstChannels != 4) {
        SetError("destination must have 3 or 4 channels");
        return -1;
    }

    const GlToneMapConfig config = GetConfig();
    if (config.enabled == 0) {
        SetError("tone mapping is disabled");
        return -1;
    }

    const float exposureGain = std::pow(2.0f, config.exposure);

    float peak = config.source_peak_nits;
    if (peak <= 0.0f) {
        const float maxLuma =
            ComputeRadiancePeak(src, width, height, srcChannels);
        peak = maxLuma * exposureGain;
    } else {
        peak *= exposureGain;
    }
    peak = std::min(std::max(peak, config.target_nits), kMaxNits);

    ToneMapPass pass{};
    pass.internalFormat = (srcChannels == 4) ? GL_RGBA32F : GL_RGB32F;
    pass.format = (srcChannels == 4) ? GL_RGBA : GL_RGB;
    pass.type = GL_FLOAT;
    pass.data = src;
    pass.sampleScale = 1.0f;
    pass.alphaScale = 1.0f;
    pass.transfer = 2;
    pass.srcChannels = srcChannels;
    pass.bt2020 = false;
    pass.targetNits = config.target_nits;
    pass.peakNits = peak;
    pass.exposureGain = exposureGain;
    pass.hlgPeak = kHlgReferencePeak;
    pass.op = config.op;
    pass.dstChannels = dstChannels;
    return DrawToneMap(pass, width, height, dst);
}

} // namespace ImageGL
