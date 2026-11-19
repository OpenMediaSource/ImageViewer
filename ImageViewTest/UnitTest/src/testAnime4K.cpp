#include "test.h"
#include "glformattrans.h"
#include "glheadless.h"
#include "gldenoise.h"
#include "glpostprocess.h"
#include "glwatermark.h"
#include "gldeblur.h"
#include "glrestore.h"
#include "glscale.h"
#include "gl_debug.h"
#include "image.h"
#include "imageformat.h"
#include "imagedefines.h"

#include <glad/glad.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

using namespace Format;
using namespace ImageGL;

extern int BayerBilinear(const unsigned char* bayer, unsigned char* rgb,
                         int sx, int sy, int tile);

namespace {

class ScopedScaleConfig
{
public:
    ScopedScaleConfig()
    {
        GlScaleConfig previous{};
        previous.struct_size = sizeof(GlScaleConfig);
        if (GlScaleGetConfig(&previous) == 0) {
            enabled_ = previous.enabled;
            backend_ = previous.backend;
            approximate_ = previous.allow_approximate;
            maxTextureMb_ = previous.max_texture_mb;
            debugLog_ = previous.debug_log;
            preset_ = previous.preset == nullptr ? "" : previous.preset;
            chain_ = previous.chain == nullptr ? "" : previous.chain;
        }
    }

    explicit ScopedScaleConfig(const char* preset) : ScopedScaleConfig()
    {
        ConfigurePreset(preset);
    }

    ~ScopedScaleConfig()
    {
        GlScaleConfig restore{};
        restore.struct_size = sizeof(GlScaleConfig);
        restore.enabled = enabled_;
        restore.preset = preset_.c_str();
        restore.chain = chain_.c_str();
        restore.backend = backend_;
        restore.allow_approximate = approximate_;
        restore.max_texture_mb = maxTextureMb_;
        restore.debug_log = debugLog_;
        GlScaleConfigure(&restore);
    }

    ScopedScaleConfig(const ScopedScaleConfig&) = delete;
    ScopedScaleConfig& operator=(const ScopedScaleConfig&) = delete;

    static bool ConfigurePreset(const char* preset)
    {
        GlScaleConfig config{};
        config.struct_size = sizeof(GlScaleConfig);
        config.enabled = 1;
        config.preset = preset;
        config.backend = GL_GPU_BACKEND_ANIME4K;
        return GlScaleConfigure(&config) == 0;
    }

    static bool ConfigureChain(const char* chain)
    {
        GlScaleConfig config{};
        config.struct_size = sizeof(GlScaleConfig);
        config.enabled = 1;
        config.preset = "off";
        config.chain = chain;
        config.backend = GL_GPU_BACKEND_ANIME4K;
        return GlScaleConfigure(&config) == 0;
    }

private:
    int enabled_ = 0;
    GlGpuBackend backend_ = GL_GPU_BACKEND_AUTO;
    int approximate_ = 0;
    int maxTextureMb_ = 0;
    int debugLog_ = 0;
    std::string preset_ = "off";
    std::string chain_;
};

bool GpuTestsEnabled()
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    return runGpu != nullptr && std::string(runGpu) == "1";
}

bool ContainsNonZero(const std::vector<unsigned char>& values)
{
    for (unsigned char value : values) {
        if (value != 0) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST(Anime4K, ShaderAssetsAreAvailable)
{
    EXPECT_TRUE(GlScaleIsAvailable()) << GlScaleLastError();
}

TEST(Anime4K, ScaleRejectsInvalidArguments)
{
    const int srcW = 2;
    const int srcH = 2;
    std::vector<unsigned char> src(
        static_cast<size_t>(srcW) * srcH * 4, 0);
    std::vector<unsigned char> dst(
        static_cast<size_t>(srcW * 4) * (srcH * 4) * 4, 0);

    EXPECT_EQ(GlScale(nullptr, srcW, srcH,
                             dst.data(), srcW * 4, srcH * 4),
              -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("invalid"),
              std::string::npos);

    EXPECT_EQ(GlScale(src.data(), 0, srcH,
                             dst.data(), srcW * 4, srcH * 4),
              -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("invalid"),
              std::string::npos);

    EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                             nullptr, srcW * 4, srcH * 4),
              -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("invalid"),
              std::string::npos);
}

TEST(Anime4K, ScaleRejectsNonExactScaleFactors)
{
    ScopedScaleConfig preset("fast-a");

    const int srcW = 3;
    const int srcH = 3;
    std::vector<unsigned char> src(
        static_cast<size_t>(srcW) * srcH * 4, 0);
    std::vector<unsigned char> dst(
        static_cast<size_t>(srcW * 3) * (srcH * 3) * 4, 0);

    EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                             dst.data(), srcW * 3, srcH * 3),
              -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("exact 2x or 4x"),
              std::string::npos);

    EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                             dst.data(), srcW * 2, srcH * 3),
              -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("exact 2x or 4x"),
              std::string::npos);
}

TEST(Anime4K, ScaleRejectsDisabledAndUnknownPresets)
{
    const int srcW = 2;
    const int srcH = 2;
    std::vector<unsigned char> src(
        static_cast<size_t>(srcW) * srcH * 4, 0);
    std::vector<unsigned char> dst(
        static_cast<size_t>(srcW * 2) * (srcH * 2) * 4, 0);

    {
        ScopedScaleConfig preset("off");
        EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                                 dst.data(), srcW * 2, srcH * 2),
                  -1);
        EXPECT_NE(std::string(GlScaleLastError()).find("disabled"),
                  std::string::npos);
    }

    {
        GlScaleResetConfig();
        GlScaleConfig config{};
        config.struct_size = sizeof(GlScaleConfig);
        config.enabled = 1;
        config.preset = "not-a-preset";
        EXPECT_EQ(GlScaleConfigure(&config), -1);
        EXPECT_NE(std::string(GlScaleLastError()).find("unknown preset"),
                  std::string::npos);
        EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                                 dst.data(), srcW * 2, srcH * 2),
                  -1);
        EXPECT_NE(std::string(GlScaleLastError()).find("disabled"),
                  std::string::npos);
    }
}

TEST(Anime4K, ConfigureRejectsInvalidConfig)
{
    GlScaleResetConfig();
    EXPECT_EQ(GlScaleConfigure(nullptr), -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("invalid"),
              std::string::npos);

    GlScaleConfig config{};
    config.struct_size = 1;
    EXPECT_EQ(GlScaleConfigure(&config), -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("struct size"),
              std::string::npos);

    config.struct_size = sizeof(GlScaleConfig);
    config.backend = static_cast<GlGpuBackend>(99);
    EXPECT_EQ(GlScaleConfigure(&config), -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("backend"),
              std::string::npos);

    config.backend = GL_GPU_BACKEND_AUTO;
    config.max_texture_mb = -1;
    EXPECT_EQ(GlScaleConfigure(&config), -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("max_texture_mb"),
              std::string::npos);
}

TEST(Anime4K, ConfigureRejectsUnknownShader)
{
    GlScaleResetConfig();
    GlScaleConfig config{};
    config.struct_size = sizeof(GlScaleConfig);
    config.enabled = 1;
    config.preset = "off";
    config.chain = "Anime4K_Definitely_Not_A_Shader";
    EXPECT_EQ(GlScaleConfigure(&config), -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("unknown shader"),
              std::string::npos);
}

TEST(Anime4K, ConfigureAcceptsChainAndRoundTrips)
{
    GlScaleResetConfig();
    GlScaleConfig config{};
    config.struct_size = sizeof(GlScaleConfig);
    config.enabled = 1;
    config.preset = "off";
    config.chain = "Anime4K_Clamp_Highlights, Anime4K_Restore_CNN_M";
    config.backend = GL_GPU_BACKEND_ANIME4K;
    config.allow_approximate = 1;
    config.max_texture_mb = 64;
    ASSERT_EQ(GlScaleConfigure(&config), 0) << GlScaleLastError();

    GlScaleConfig out{};
    out.struct_size = sizeof(GlScaleConfig);
    ASSERT_EQ(GlScaleGetConfig(&out), 0);
    EXPECT_EQ(out.enabled, 1);
    EXPECT_STREQ(out.preset, "off");
    EXPECT_STREQ(out.chain,
                 "Anime4K_Clamp_Highlights.glsl,"
                 "Anime4K_Restore_CNN_M.glsl");
    EXPECT_EQ(out.backend, GL_GPU_BACKEND_ANIME4K);
    EXPECT_EQ(out.allow_approximate, 1);
    EXPECT_EQ(out.max_texture_mb, 64);
    GlScaleResetConfig();
}

TEST(Anime4K, CpuBackendDisablesGpuScale)
{
    ScopedScaleConfig guard;
    GlScaleConfig config{};
    config.struct_size = sizeof(GlScaleConfig);
    config.enabled = 1;
    config.preset = "fast-a";
    config.backend = GL_GPU_BACKEND_CPU;
    ASSERT_EQ(GlScaleConfigure(&config), 0) << GlScaleLastError();

    std::vector<unsigned char> src(2 * 2 * 4, 0);
    std::vector<unsigned char> dst(4 * 4 * 4, 0);
    EXPECT_EQ(GlScale(src.data(), 2, 2, dst.data(), 4, 4), -1);
    EXPECT_NE(std::string(GlScaleLastError()).find("disabled"),
              std::string::npos);
}

TEST(Anime4K, ImScaleUsesCpuForNonRgbaAndNonExactScale)
{
    ScopedScaleConfig preset("fast-a");

    {
        const int srcW = 4;
        const int srcH = 4;
        const int dstW = 8;
        const int dstH = 8;
        std::vector<unsigned char> src(
            static_cast<size_t>(srcW) * srcH * 3, 0);
        std::vector<unsigned char> dst(
            static_cast<size_t>(dstW) * dstH * 3, 0);
        for (size_t i = 0; i < src.size(); ++i) {
            src[i] = static_cast<unsigned char>((i * 11 + 5) & 0xFF);
        }

        EXPECT_EQ(Image::ImScale(srcW, srcH, src.data(), dstW, dstH,
                                 IMAGE_FORMAT_RGB24, dst.data()),
                  IMAGE_ERROR_OK);
        EXPECT_TRUE(ContainsNonZero(dst));
    }

    {
        const int srcW = 4;
        const int srcH = 4;
        const int dstW = 12;
        const int dstH = 12;
        std::vector<unsigned char> src(
            static_cast<size_t>(srcW) * srcH * 4, 0);
        std::vector<unsigned char> dst(
            static_cast<size_t>(dstW) * dstH * 4, 0);
        for (size_t i = 0; i < src.size(); ++i) {
            src[i] = static_cast<unsigned char>((i * 13 + 7) & 0xFF);
        }

        EXPECT_EQ(Image::ImScale(srcW, srcH, src.data(), dstW, dstH,
                                 IMAGE_FORMAT_RGBA, dst.data()),
                  IMAGE_ERROR_OK);
        EXPECT_TRUE(ContainsNonZero(dst));
    }
}

TEST(Anime4K, GpuPresetsWhenRequested)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    GlScaleResetConfig();
    if (GlInitHeadless() != 0) {
        std::fprintf(stderr, "headless OpenGL unavailable\n");
        return;
    }
    if (!GlHeadlessSupportsGL33()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "OpenGL 3.3 unavailable\n");
        return;
    }

    const int srcW = 16;
    const int srcH = 16;
    std::vector<unsigned char> src(
        static_cast<size_t>(srcW) * srcH * 4, 0);
    for (size_t i = 0; i < src.size(); ++i) {
        src[i] = static_cast<unsigned char>((i * 13 + 7) & 0xFF);
    }

    const char* presets[] = {
        "fast-a", "fast-b", "fast-c", "fast-d", "hq-a", "hq-b", "hq-c", "hq-d",
    };
    for (const char* preset : presets) {
        for (int factor : {2, 4}) {
            SCOPED_TRACE(preset);
            SCOPED_TRACE(factor);
            ScopedScaleConfig scoped(preset);

            const int dstW = srcW * factor;
            const int dstH = srcH * factor;
            std::vector<unsigned char> dst(
                static_cast<size_t>(dstW) * dstH * 4, 0);
            EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                                     dst.data(), dstW, dstH),
                      0) << GlScaleLastError();
            EXPECT_STREQ(GlScaleLastError(), "");

            bool nonzero = false;
            for (unsigned char value : dst) {
                if (value != 0) {
                    nonzero = true;
                    break;
                }
            }
            EXPECT_TRUE(nonzero);
        }
    }

    {
        ScopedScaleConfig guard;
        GlScaleConfig custom{};
        custom.struct_size = sizeof(GlScaleConfig);
        custom.enabled = 1;
        custom.preset = "off";
        custom.chain =
            "Anime4K_Clamp_Highlights,Anime4K_Upscale_CNN_x2_M";
        custom.backend = GL_GPU_BACKEND_ANIME4K;
        ASSERT_EQ(GlScaleConfigure(&custom), 0) << GlScaleLastError();

        std::vector<unsigned char> chainDst(
            static_cast<size_t>(srcW * 2) * (srcH * 2) * 4, 0);
        EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                                 chainDst.data(), srcW * 2, srcH * 2),
                  0) << GlScaleLastError();
        EXPECT_TRUE(ContainsNonZero(chainDst));
    }

    {
        ScopedScaleConfig guard("fast-a");
        std::vector<unsigned char> invalidDst(
            static_cast<size_t>(srcW * 3) * (srcH * 3) * 4, 0);
        EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                                 invalidDst.data(), srcW * 3, srcH * 3),
                  -1);
        EXPECT_NE(std::string(GlScaleLastError()).find("exact 2x or 4x"),
                  std::string::npos);
    }

    {
        ScopedScaleConfig guard;
        GlScaleConfig approximate{};
        approximate.struct_size = sizeof(GlScaleConfig);
        approximate.enabled = 1;
        approximate.preset = "fast-a";
        approximate.backend = GL_GPU_BACKEND_ANIME4K;
        approximate.allow_approximate = 1;
        ASSERT_EQ(GlScaleConfigure(&approximate), 0)
            << GlScaleLastError();
        std::vector<unsigned char> approximateDst(
            static_cast<size_t>(srcW * 3) * (srcH * 3) * 4, 0);
        EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                                 approximateDst.data(), srcW * 3, srcH * 3),
                  0) << GlScaleLastError();
        EXPECT_TRUE(ContainsNonZero(approximateDst));
    }

    ScopedScaleConfig fastA("fast-a");
    std::vector<unsigned char> scaled(
        static_cast<size_t>(srcW * 2) * (srcH * 2) * 4, 0);
    EXPECT_EQ(Image::ImScale(srcW, srcH, src.data(), srcW * 2, srcH * 2,
                             IMAGE_FORMAT_RGBA, scaled.data()),
              0);
    bool scaledNonzero = false;
    for (unsigned char value : scaled) {
        if (value != 0) {
            scaledNonzero = true;
            break;
        }
    }
    EXPECT_TRUE(scaledNonzero);

    std::vector<unsigned char> opaqueSrc = src;
    for (size_t i = 3; i < opaqueSrc.size(); i += 4) {
        opaqueSrc[i] = 255;
    }
    std::vector<unsigned char> opaqueDst(
        static_cast<size_t>(srcW * 2) * (srcH * 2) * 4, 0);
    EXPECT_EQ(GlScale(opaqueSrc.data(), srcW, srcH,
                             opaqueDst.data(), srcW * 2, srcH * 2),
              0) << GlScaleLastError();
    for (size_t i = 3; i < opaqueDst.size(); i += 4) {
        EXPECT_EQ(opaqueDst[i], 255);
    }

    GlShutdownHeadless();
    GlScaleResetConfig();
}

TEST(Anime4K, GpuStateIsRestored)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    ScopedScaleConfig preset("fast-a");
    if (GlInitHeadless() != 0) {
        std::fprintf(stderr, "headless OpenGL unavailable\n");
        return;
    }
    if (!GlHeadlessSupportsGL33()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "OpenGL 3.3 unavailable\n");
        return;
    }
    if (!GlMakeHeadlessCurrent()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "headless context unavailable\n");
        return;
    }

    GLuint texture = 0;
    GLuint sampler = 0;
    GLuint buffer = 0;
    GLuint drawFbo = 0;
    GLuint readFbo = 0;
    glGenTextures(1, &texture);
    glGenSamplers(1, &sampler);
    glGenBuffers(1, &buffer);
    glGenFramebuffers(1, &drawFbo);
    glGenFramebuffers(1, &readFbo);

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, readFbo);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, texture);
    glBindSampler(3, sampler);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, 16, nullptr, GL_STATIC_DRAW);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 7);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glEnable(GL_STENCIL_TEST);
    glEnable(GL_RASTERIZER_DISCARD);

    const int srcW = 8;
    const int srcH = 8;
    std::vector<unsigned char> src(
        static_cast<size_t>(srcW) * srcH * 4, 0);
    for (size_t i = 0; i < src.size(); ++i) {
        src[i] = static_cast<unsigned char>((i * 13 + 7) & 0xFF);
    }
    std::vector<unsigned char> dst(
        static_cast<size_t>(srcW * 2) * (srcH * 2) * 4, 0);

    EXPECT_EQ(GlScale(src.data(), srcW, srcH,
                             dst.data(), srcW * 2, srcH * 2),
              0) << GlScaleLastError();

    GLint value = 0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &value);
    EXPECT_EQ(value, static_cast<GLint>(GL_TEXTURE3));
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &value);
    EXPECT_EQ(value, static_cast<GLint>(texture));
    glGetIntegerv(GL_SAMPLER_BINDING, &value);
    EXPECT_EQ(value, static_cast<GLint>(sampler));
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &value);
    EXPECT_EQ(value, static_cast<GLint>(buffer));
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &value);
    EXPECT_EQ(value, 7);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &value);
    EXPECT_EQ(value, static_cast<GLint>(drawFbo));
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &value);
    EXPECT_EQ(value, static_cast<GLint>(readFbo));

    GLboolean colorMask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
    glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
    EXPECT_EQ(colorMask[0], GL_FALSE);
    EXPECT_EQ(colorMask[1], GL_FALSE);
    EXPECT_EQ(colorMask[2], GL_FALSE);
    EXPECT_EQ(colorMask[3], GL_FALSE);
    EXPECT_EQ(glIsEnabled(GL_STENCIL_TEST), GL_TRUE);
    EXPECT_EQ(glIsEnabled(GL_RASTERIZER_DISCARD), GL_TRUE);

    glBindSampler(3, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_RASTERIZER_DISCARD);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

    glDeleteFramebuffers(1, &readFbo);
    glDeleteFramebuffers(1, &drawFbo);
    glDeleteBuffers(1, &buffer);
    glDeleteSamplers(1, &sampler);
    glDeleteTextures(1, &texture);

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
}

TEST(Anime4K, ImScaleFallsBackToCpuWhenDisabled)
{
    GlScaleResetConfig();

    const int srcW = 4;
    const int srcH = 4;
    const int dstW = 8;
    const int dstH = 8;
    std::vector<unsigned char> src(
        static_cast<size_t>(srcW) * srcH * 4, 0);
    std::vector<unsigned char> dst(
        static_cast<size_t>(dstW) * dstH * 4, 0);
    for (size_t i = 0; i < src.size(); ++i) {
        src[i] = static_cast<unsigned char>((i * 17 + 3) & 0xFF);
    }

    EXPECT_EQ(Image::ImScale(srcW, srcH, src.data(), dstW, dstH,
                             IMAGE_FORMAT_RGBA, dst.data()),
              IMAGE_ERROR_OK);

    bool nonzero = false;
    for (unsigned char value : dst) {
        if (value != 0) {
            nonzero = true;
            break;
        }
    }
    EXPECT_TRUE(nonzero);
}

TEST(FormatConverter, ConvertsBgr24ToRgba)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    if (GlInitHeadless() != 0) {
        std::fprintf(stderr, "headless OpenGL unavailable\n");
        return;
    }
    if (!GlHeadlessSupportsGL33()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "OpenGL 3.3 unavailable\n");
        return;
    }
    if (!GlMakeHeadlessCurrent()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "headless context unavailable\n");
        return;
    }

    {
        unsigned char src[3] = { 10, 20, 30 };
        unsigned char dst[4] = { 0, 0, 0, 0 };

        EXPECT_EQ(GlFormatConvert(src, IMAGE_FORMAT_BGR24, 1, 1, dst,
                                  IMAGE_FORMAT_RGBA), 0)
            << GlFormatLastError();
        EXPECT_EQ(dst[0], 30);
        EXPECT_EQ(dst[1], 20);
        EXPECT_EQ(dst[2], 10);
        EXPECT_EQ(dst[3], 255);
    }

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
}

TEST(FormatConverter, ConvertsToRgb24)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    if (GlInitHeadless() != 0) {
        std::fprintf(stderr, "headless OpenGL unavailable\n");
        return;
    }
    if (!GlHeadlessSupportsGL33()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "OpenGL 3.3 unavailable\n");
        return;
    }
    if (!GlMakeHeadlessCurrent()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "headless context unavailable\n");
        return;
    }

    {
        // BGR24 -> RGB24, 1x1. The trailing sentinel proves only 3 bytes are
        // written per pixel.
        unsigned char src[3] = { 10, 20, 30 };
        unsigned char dst[4] = { 0xAA, 0xAA, 0xAA, 0xAA };

        EXPECT_EQ(GlFormatConvert(src, IMAGE_FORMAT_BGR24, 1, 1, dst,
                                  IMAGE_FORMAT_RGB24), 0)
            << GlFormatLastError();
        EXPECT_EQ(dst[0], 30);
        EXPECT_EQ(dst[1], 20);
        EXPECT_EQ(dst[2], 10);
        EXPECT_EQ(dst[3], 0xAA);
    }

    {
        // RGBA -> RGB24 drops alpha; odd width checks GL_PACK_ALIGNMENT=1.
        const int width = 3;
        const int height = 2;
        std::vector<unsigned char> src(
            static_cast<size_t>(width) * height * 4, 0);
        for (size_t i = 0; i < src.size(); ++i) {
            src[i] = static_cast<unsigned char>((i * 29 + 7) & 0xFF);
        }

        std::vector<unsigned char> rgba(
            static_cast<size_t>(width) * height * 4, 0);
        std::vector<unsigned char> rgb(
            static_cast<size_t>(width) * height * 3, 0);

        ASSERT_EQ(GlFormatConvert(src.data(), IMAGE_FORMAT_RGBA,
                                  width, height, rgba.data(),
                                  IMAGE_FORMAT_RGBA),
                  0) << GlFormatLastError();
        ASSERT_EQ(GlFormatConvert(src.data(), IMAGE_FORMAT_RGBA,
                                  width, height, rgb.data(),
                                  IMAGE_FORMAT_RGB24),
                  0) << GlFormatLastError();

        for (int p = 0; p < width * height; ++p) {
            for (int c = 0; c < 3; ++c) {
                EXPECT_EQ(rgb[p * 3 + c], rgba[p * 4 + c])
                    << "pixel=" << p << " channel=" << c;
            }
        }
    }

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
}

TEST(FormatConverter, OutputSizeAndSupportedMatrix)
{
    EXPECT_EQ(GlFormatConvertOutputSize(4, 3, IMAGE_FORMAT_RGBA), 48u);
    EXPECT_EQ(GlFormatConvertOutputSize(4, 3, IMAGE_FORMAT_RGB24), 36u);
    EXPECT_EQ(GlFormatConvertOutputSize(4, 3, IMAGE_FORMAT_NV12), 0u);
    EXPECT_EQ(GlFormatConvertOutputSize(4, 4, IMAGE_FORMAT_NV12), 24u);
    EXPECT_EQ(GlFormatConvertOutputSize(4, 4, IMAGE_FORMAT_P010), 48u);
    EXPECT_EQ(GlFormatConvertOutputSize(4, 3, IMAGE_FORMAT_YUY2), 24u);
    EXPECT_EQ(GlFormatConvertOutputSize(0, 3, IMAGE_FORMAT_RGBA), 0u);
    EXPECT_EQ(GlFormatConvertOutputSize(4, -1, IMAGE_FORMAT_RGBA), 0u);

    // Every source with a conversion shader can target RGBA or RGB24.
    EXPECT_TRUE(GlFormatConvertSupported(IMAGE_FORMAT_BGR24,
                                         IMAGE_FORMAT_RGBA));
    EXPECT_TRUE(GlFormatConvertSupported(IMAGE_FORMAT_NV12,
                                         IMAGE_FORMAT_RGB24));
    // YUV destinations accept only RGBA/RGB24 sources.
    EXPECT_TRUE(GlFormatConvertSupported(IMAGE_FORMAT_RGBA,
                                         IMAGE_FORMAT_NV12));
    EXPECT_TRUE(GlFormatConvertSupported(IMAGE_FORMAT_RGB24,
                                         IMAGE_FORMAT_P010));
    EXPECT_FALSE(GlFormatConvertSupported(IMAGE_FORMAT_BGR24,
                                          IMAGE_FORMAT_NV12));
    EXPECT_FALSE(GlFormatConvertSupported(IMAGE_FORMAT_NV12,
                                          IMAGE_FORMAT_NV12));
    // Formats without a shader are unsupported.
    EXPECT_FALSE(GlFormatConvertSupported(IMAGE_FORMAT_NONE,
                                          IMAGE_FORMAT_RGBA));
}

TEST(FormatConverter, RejectsUnsupportedDestination)
{
    // Destination validation happens before any GL work, so this runs without
    // a GPU/headless context.
    unsigned char src[4] = { 1, 2, 3, 4 };
    unsigned char dst[8] = { 0 };

    EXPECT_EQ(GlFormatConvert(src, IMAGE_FORMAT_RGBA, 1, 1, dst,
                              IMAGE_FORMAT_BGR24), -1);
    EXPECT_NE(std::string(GlFormatLastError()).find("destination"),
              std::string::npos);

    // YUV destinations reject unsupported sources before any GL work.
    EXPECT_EQ(GlFormatConvert(src, IMAGE_FORMAT_NV12, 2, 2, dst,
                              IMAGE_FORMAT_NV12), -1);
    EXPECT_NE(std::string(GlFormatLastError()).find("source"),
              std::string::npos);

    // Invalid arguments.
    EXPECT_EQ(GlFormatConvert(nullptr, IMAGE_FORMAT_RGBA, 1, 1, dst,
                              IMAGE_FORMAT_RGBA), -1);
    EXPECT_EQ(GlFormatConvert(src, IMAGE_FORMAT_RGBA, 0, 1, dst,
                              IMAGE_FORMAT_RGBA), -1);
}

TEST(FormatConverter, GpuRgb24ToRgb24Identity)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    // Odd width also exercises GL_PACK_ALIGNMENT=1 on the readback path.
    const int width = 3;
    const int height = 2;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 3, 0);
    for (size_t i = 0; i < src.size(); ++i) {
        src[i] = static_cast<unsigned char>((i * 37 + 3) & 0xFF);
    }
    // Trailing sentinel proves exactly 3 * w * h bytes are written.
    std::vector<unsigned char> dst(src.size() + 1, 0xAA);

    ASSERT_EQ(GlFormatConvert(src.data(), IMAGE_FORMAT_RGB24,
                              width, height, dst.data(),
                              IMAGE_FORMAT_RGB24),
              0) << GlFormatLastError();
    for (size_t i = 0; i < src.size(); ++i) {
        EXPECT_EQ(dst[i], src[i]) << "byte=" << i;
    }
    EXPECT_EQ(dst[src.size()], 0xAA);
}

TEST(FormatConverter, Bayer8MatchesCpuBilinearInterior)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    if (GlInitHeadless() != 0) {
        std::fprintf(stderr, "headless OpenGL unavailable\n");
        return;
    }
    if (!GlHeadlessSupportsGL33()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "OpenGL 3.3 unavailable\n");
        return;
    }
    if (!GlMakeHeadlessCurrent()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "headless context unavailable\n");
        return;
    }
    const int formats[4] = {
        IMAGE_FORMAT_BAYER8_RGGB,
        IMAGE_FORMAT_BAYER8_GRBG,
        IMAGE_FORMAT_BAYER8_BGGR,
        IMAGE_FORMAT_BAYER8_GBRG
    };
    const int width = 9;
    const int height = 9;

    for (int format : formats) {
        std::vector<unsigned char> src(
            static_cast<size_t>(width) * height, 0);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                src[static_cast<size_t>(y) * width + x] =
                    static_cast<unsigned char>(
                        (x * 37 + y * 53 + x * y * 11 + 13) & 0xFF);
            }
        }

        std::vector<unsigned char> cpu(
            static_cast<size_t>(width) * height * 3, 0);
        std::vector<unsigned char> gpu(
            static_cast<size_t>(width) * height * 4, 0);

        BayerBilinear(src.data(), cpu.data(), width, height, format);

        ASSERT_EQ(GlFormatConvert(src.data(), format, width, height,
                                  gpu.data(), IMAGE_FORMAT_RGBA),
                  0) << GlFormatLastError() << " format=" << format;

        for (int y = 1; y < height - 1; ++y) {
            for (int x = 1; x < width - 1; ++x) {
                const size_t pixel = static_cast<size_t>(y) * width + x;
                for (int c = 0; c < 3; ++c) {
                    EXPECT_NEAR(gpu[pixel * 4 + c], cpu[pixel * 3 + c], 2)
                        << "format=" << format
                        << " x=" << x << " y=" << y << " c=" << c;
                }
                EXPECT_EQ(gpu[pixel * 4 + 3], 255);
            }
        }
    }

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
}

TEST(FormatConverter, BayerHighBitDepthMatchesBayer8)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    if (GlInitHeadless() != 0) {
        std::fprintf(stderr, "headless OpenGL unavailable\n");
        return;
    }
    if (!GlHeadlessSupportsGL33()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "OpenGL 3.3 unavailable\n");
        return;
    }
    if (!GlMakeHeadlessCurrent()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "headless context unavailable\n");
        return;
    }

    const int bayer8[4] = {
        IMAGE_FORMAT_BAYER8_RGGB,
        IMAGE_FORMAT_BAYER8_GRBG,
        IMAGE_FORMAT_BAYER8_BGGR,
        IMAGE_FORMAT_BAYER8_GBRG
    };
    const int bayer10[4] = {
        IMAGE_FORMAT_BAYER10_RGGB,
        IMAGE_FORMAT_BAYER10_GRBG,
        IMAGE_FORMAT_BAYER10_BGGR,
        IMAGE_FORMAT_BAYER10_GBRG
    };
    const int bayer12[4] = {
        IMAGE_FORMAT_BAYER12_RGGB,
        IMAGE_FORMAT_BAYER12_GRBG,
        IMAGE_FORMAT_BAYER12_BGGR,
        IMAGE_FORMAT_BAYER12_GBRG
    };
    const int bayer16[4] = {
        IMAGE_FORMAT_BAYER16_RGGB,
        IMAGE_FORMAT_BAYER16_GRBG,
        IMAGE_FORMAT_BAYER16_BGGR,
        IMAGE_FORMAT_BAYER16_GBRG
    };
    const int* highBitFormats[3] = { bayer10, bayer12, bayer16 };
    const int highBitMax[3] = { 1023, 4095, 65535 };
    const int highBitDepth[3] = { 10, 12, 16 };
    const int width = 7;
    const int height = 7;

    for (int pattern = 0; pattern < 4; ++pattern) {
        std::vector<unsigned char> src8(
            static_cast<size_t>(width) * height, 0);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                src8[static_cast<size_t>(y) * width + x] =
                    static_cast<unsigned char>(
                        (x * 29 + y * 47 + x * y * 7 + 31) & 0xFF);
            }
        }

        std::vector<unsigned char> reference(
            static_cast<size_t>(width) * height * 4, 0);
        ASSERT_EQ(GlFormatConvert(src8.data(), bayer8[pattern],
                                  width, height, reference.data(),
                                  IMAGE_FORMAT_RGBA),
                  0) << GlFormatLastError();

        for (int depthIndex = 0; depthIndex < 3; ++depthIndex) {
            const int maxValue = highBitMax[depthIndex];
            std::vector<unsigned short> src16(
                static_cast<size_t>(width) * height, 0);
            for (size_t i = 0; i < src16.size(); ++i) {
                const unsigned int scaled =
                    static_cast<unsigned int>(src8[i]) * maxValue;
                src16[i] = static_cast<unsigned short>(
                    (scaled + 127) / 255);
            }

            std::vector<unsigned char> gpu(
                static_cast<size_t>(width) * height * 4, 0);
            ASSERT_EQ(GlFormatConvert(
                          reinterpret_cast<const unsigned char*>(
                              src16.data()),
                          highBitFormats[depthIndex][pattern],
                          width, height, gpu.data(), IMAGE_FORMAT_RGBA),
                      0) << GlFormatLastError()
                        << " depth=" << highBitDepth[depthIndex]
                        << " pattern=" << pattern;

            for (size_t i = 0; i < gpu.size(); ++i) {
                EXPECT_NEAR(gpu[i], reference[i], 1)
                    << "depth=" << highBitDepth[depthIndex]
                    << " pattern=" << pattern << " index=" << i;
            }
        }
    }

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
}

TEST(FormatConverter, BayerEdgePixelsUseClampedNeighbors)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    if (GlInitHeadless() != 0) {
        std::fprintf(stderr, "headless OpenGL unavailable\n");
        return;
    }
    if (!GlHeadlessSupportsGL33()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "OpenGL 3.3 unavailable\n");
        return;
    }
    if (!GlMakeHeadlessCurrent()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "headless context unavailable\n");
        return;
    }

    const int formats[4] = {
        IMAGE_FORMAT_BAYER8_RGGB,
        IMAGE_FORMAT_BAYER8_GRBG,
        IMAGE_FORMAT_BAYER8_BGGR,
        IMAGE_FORMAT_BAYER8_GBRG
    };
    const int width = 5;
    const int height = 5;
    const unsigned char level = 200;

    for (int format : formats) {
        std::vector<unsigned char> src(
            static_cast<size_t>(width) * height, level);
        std::vector<unsigned char> gpu(
            static_cast<size_t>(width) * height * 4, 0);

        ASSERT_EQ(GlFormatConvert(src.data(), format, width, height,
                                  gpu.data(), IMAGE_FORMAT_RGBA),
                  0) << GlFormatLastError() << " format=" << format;

        for (size_t pixel = 0; pixel < src.size(); ++pixel) {
            EXPECT_EQ(gpu[pixel * 4 + 0], level)
                << "format=" << format << " pixel=" << pixel;
            EXPECT_EQ(gpu[pixel * 4 + 1], level)
                << "format=" << format << " pixel=" << pixel;
            EXPECT_EQ(gpu[pixel * 4 + 2], level)
                << "format=" << format << " pixel=" << pixel;
            EXPECT_EQ(gpu[pixel * 4 + 3], 255);
        }
    }

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
}

TEST(FormatConverter, PreservesGpuState)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    if (GlInitHeadless() != 0) {
        std::fprintf(stderr, "headless OpenGL unavailable\n");
        return;
    }
    if (!GlHeadlessSupportsGL33()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "OpenGL 3.3 unavailable\n");
        return;
    }
    if (!GlMakeHeadlessCurrent()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "headless context unavailable\n");
        return;
    }

    GLuint texture = 0;
    GLuint sampler = 0;
    GLuint buffer = 0;
    GLuint drawFbo = 0;
    GLuint readFbo = 0;
    glGenTextures(1, &texture);
    glGenSamplers(1, &sampler);
    glGenBuffers(1, &buffer);
    glGenFramebuffers(1, &drawFbo);
    glGenFramebuffers(1, &readFbo);

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, readFbo);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, texture);
    glBindSampler(3, sampler);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, 16, nullptr, GL_STATIC_DRAW);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 7);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glEnable(GL_STENCIL_TEST);
    glEnable(GL_RASTERIZER_DISCARD);

    {
        unsigned char src[3] = { 1, 2, 3 };
        unsigned char dst[4] = { 0, 0, 0, 0 };

        EXPECT_EQ(GlFormatConvert(src, IMAGE_FORMAT_BGR24, 1, 1, dst,
                                  IMAGE_FORMAT_RGBA), 0)
            << GlFormatLastError();
    }

    GLint value = 0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &value);
    EXPECT_EQ(value, static_cast<GLint>(GL_TEXTURE3));
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &value);
    EXPECT_EQ(value, static_cast<GLint>(texture));
    glGetIntegerv(GL_SAMPLER_BINDING, &value);
    EXPECT_EQ(value, static_cast<GLint>(sampler));
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &value);
    EXPECT_EQ(value, static_cast<GLint>(buffer));
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &value);
    EXPECT_EQ(value, 7);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &value);
    EXPECT_EQ(value, static_cast<GLint>(drawFbo));
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &value);
    EXPECT_EQ(value, static_cast<GLint>(readFbo));

    GLboolean colorMask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
    glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
    EXPECT_EQ(colorMask[0], GL_FALSE);
    EXPECT_EQ(colorMask[1], GL_FALSE);
    EXPECT_EQ(colorMask[2], GL_FALSE);
    EXPECT_EQ(colorMask[3], GL_FALSE);
    EXPECT_EQ(glIsEnabled(GL_STENCIL_TEST), GL_TRUE);
    EXPECT_EQ(glIsEnabled(GL_RASTERIZER_DISCARD), GL_TRUE);

    glBindSampler(3, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_RASTERIZER_DISCARD);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

    glDeleteFramebuffers(1, &readFbo);
    glDeleteFramebuffers(1, &drawFbo);
    glDeleteBuffers(1, &buffer);
    glDeleteSamplers(1, &sampler);
    glDeleteTextures(1, &texture);

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
}

TEST(FormatConverter, ConversionThenScale)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    ScopedScaleConfig preset("fast-a");
    if (GlInitHeadless() != 0) {
        std::fprintf(stderr, "headless OpenGL unavailable\n");
        return;
    }
    if (!GlHeadlessSupportsGL33()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "OpenGL 3.3 unavailable\n");
        return;
    }
    if (!GlMakeHeadlessCurrent()) {
        GlShutdownHeadless();
        std::fprintf(stderr, "headless context unavailable\n");
        return;
    }

    const int srcW = 8;
    const int srcH = 8;
    std::vector<unsigned char> bgr(
        static_cast<size_t>(srcW) * srcH * 3, 0);
    for (size_t i = 0; i < bgr.size(); ++i) {
        bgr[i] = static_cast<unsigned char>((i * 11 + 5) & 0xFF);
    }
    std::vector<unsigned char> rgba(
        static_cast<size_t>(srcW) * srcH * 4, 0);
    std::vector<unsigned char> scaled(
        static_cast<size_t>(srcW * 2) * (srcH * 2) * 4, 0);

    {
        EXPECT_EQ(GlFormatConvert(bgr.data(), IMAGE_FORMAT_BGR24,
                                  srcW, srcH, rgba.data(),
                                  IMAGE_FORMAT_RGBA),
                  0) << GlFormatLastError();
    }

    EXPECT_EQ(GlScale(rgba.data(), srcW, srcH,
                          scaled.data(), srcW * 2, srcH * 2),
              0) << GlScaleLastError();
    EXPECT_TRUE(ContainsNonZero(scaled));
    for (size_t i = 3; i < scaled.size(); i += 4) {
        EXPECT_EQ(scaled[i], 255);
    }

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
}

TEST(Denoise, ConfigureRejectsInvalidConfig)
{
    GlDenoiseResetConfig();

    GlDenoiseConfig config{};
    config.struct_size = sizeof(GlDenoiseConfig);
    EXPECT_EQ(GlDenoiseConfigure(nullptr), -1);

    config.struct_size = 4;
    EXPECT_EQ(GlDenoiseConfigure(&config), -1);
    EXPECT_NE(std::string(GlDenoiseLastError()).find("struct size"),
              std::string::npos);
    config.struct_size = sizeof(GlDenoiseConfig);

    config.enabled = 1;
    config.mode = GL_DENOISE_OFF;
    EXPECT_EQ(GlDenoiseConfigure(&config), -1);
    EXPECT_NE(std::string(GlDenoiseLastError()).find("without"),
              std::string::npos);

    config.mode = static_cast<GlDenoiseMode>(99);
    EXPECT_EQ(GlDenoiseConfigure(&config), -1);
    EXPECT_NE(std::string(GlDenoiseLastError()).find("mode"),
              std::string::npos);

    config.mode = GL_DENOISE_BILATERAL_MEDIAN;
    config.backend = static_cast<GlGpuBackend>(99);
    EXPECT_EQ(GlDenoiseConfigure(&config), -1);
    EXPECT_NE(std::string(GlDenoiseLastError()).find("backend"),
              std::string::npos);

    config.backend = GL_GPU_BACKEND_ANIME4K;
    config.max_texture_mb = -1;
    EXPECT_EQ(GlDenoiseConfigure(&config), -1);
    EXPECT_NE(std::string(GlDenoiseLastError()).find("max_texture_mb"),
              std::string::npos);

    config.max_texture_mb = 0;
    config.chain = "NoSuchDenoiseShader";
    EXPECT_EQ(GlDenoiseConfigure(&config), -1);
    EXPECT_NE(std::string(GlDenoiseLastError()).find("unknown shader"),
              std::string::npos);

    config.chain = "Anime4K_Denoise_Bilateral_Median";
    ASSERT_EQ(GlDenoiseConfigure(&config), 0) << GlDenoiseLastError();

    GlDenoiseConfig out{};
    out.struct_size = sizeof(GlDenoiseConfig);
    ASSERT_EQ(GlDenoiseGetConfig(&out), 0) << GlDenoiseLastError();
    EXPECT_EQ(out.enabled, 1);
    EXPECT_EQ(out.mode, GL_DENOISE_BILATERAL_MEDIAN);
    EXPECT_STREQ(out.chain, "Anime4K_Denoise_Bilateral_Median.glsl");

    GlDenoiseResetConfig();
    GlDenoiseConfig reset{};
    reset.struct_size = sizeof(GlDenoiseConfig);
    ASSERT_EQ(GlDenoiseGetConfig(&reset), 0);
    EXPECT_EQ(reset.enabled, 0);
    EXPECT_EQ(reset.mode, GL_DENOISE_OFF);
    EXPECT_STREQ(reset.chain, "");
}

TEST(VideoPost, ProcessShadersAvailable)
{
    EXPECT_TRUE(GlVideoPostProcessIsAvailable())
        << GlVideoPostProcessLastError();
}

TEST(VideoPost, ConfigureRejectsInvalidConfig)
{
    GlVideoPostProcessResetConfig();

    GlVideoPostConfig config{};
    config.struct_size = sizeof(GlVideoPostConfig);
    EXPECT_EQ(GlVideoPostProcessConfigure(nullptr), -1);

    config.struct_size = 4;
    EXPECT_EQ(GlVideoPostProcessConfigure(&config), -1);
    EXPECT_NE(std::string(GlVideoPostProcessLastError()).find("struct size"),
              std::string::npos);
    config.struct_size = sizeof(GlVideoPostConfig);

    config.enabled = 1;
    EXPECT_EQ(GlVideoPostProcessConfigure(&config), -1);
    EXPECT_NE(std::string(GlVideoPostProcessLastError()).find("without"),
              std::string::npos);

    config.denoise = GL_DENOISE_BILATERAL_MEDIAN;
    config.sharpen = static_cast<GlSharpenMode>(99);
    EXPECT_EQ(GlVideoPostProcessConfigure(&config), -1);
    EXPECT_NE(std::string(GlVideoPostProcessLastError()).find("sharpen"),
              std::string::npos);

    config.sharpen = GL_SHARPEN_DEBLUR_DOG;
    config.process = static_cast<GlProcessMode>(99);
    EXPECT_EQ(GlVideoPostProcessConfigure(&config), -1);
    EXPECT_NE(std::string(GlVideoPostProcessLastError()).find("process"),
              std::string::npos);

    config.process = GL_PROCESS_GRAYSCALE;
    config.chain = "NoSuchPostShader";
    EXPECT_EQ(GlVideoPostProcessConfigure(&config), -1);
    EXPECT_NE(std::string(GlVideoPostProcessLastError()).find("unknown shader"),
              std::string::npos);

    config.chain = "Anime4K_Deblur_Original";
    ASSERT_EQ(GlVideoPostProcessConfigure(&config), 0)
        << GlVideoPostProcessLastError();

    GlVideoPostConfig out{};
    out.struct_size = sizeof(GlVideoPostConfig);
    ASSERT_EQ(GlVideoPostProcessGetConfig(&out), 0)
        << GlVideoPostProcessLastError();
    EXPECT_EQ(out.enabled, 1);
    EXPECT_EQ(out.denoise, GL_DENOISE_BILATERAL_MEDIAN);
    EXPECT_EQ(out.sharpen, GL_SHARPEN_DEBLUR_DOG);
    EXPECT_EQ(out.process, GL_PROCESS_GRAYSCALE);
    EXPECT_STREQ(out.chain, "Anime4K_Deblur_Original.glsl");

    GlVideoPostProcessResetConfig();
}

TEST(Watermark, ShaderAvailable)
{
    EXPECT_TRUE(GlWatermarkIsAvailable()) << GlWatermarkLastError();
}

TEST(Watermark, ConfigureAndGet)
{
    GlWatermarkResetConfig();

    GlWatermarkConfig config{};
    config.struct_size = sizeof(GlWatermarkConfig);
    config.enabled = 1;
    config.text = "Test 123";
    config.font_pixel_height = 32;
    config.color[0] = 1.0f;
    config.color[1] = 0.5f;
    config.color[2] = 0.25f;
    config.opacity = 0.6f;
    config.center_x = 0.4f;
    config.center_y = 0.6f;
    config.height = 0.2f;
    config.rotation_degrees = -15.0f;
    config.tile = 1;
    config.tile_spacing = 0.3f;
    config.backend = GL_GPU_BACKEND_ANIME4K;

    ASSERT_EQ(GlWatermarkConfigure(&config), 0)
        << GlWatermarkLastError();

    GlWatermarkConfig out{};
    out.struct_size = sizeof(GlWatermarkConfig);
    ASSERT_EQ(GlWatermarkGetConfig(&out), 0)
        << GlWatermarkLastError();
    EXPECT_EQ(out.enabled, 1);
    EXPECT_STREQ(out.text, "Test 123");
    EXPECT_EQ(out.font_pixel_height, 32);
    EXPECT_FLOAT_EQ(out.color[0], 1.0f);
    EXPECT_FLOAT_EQ(out.color[1], 0.5f);
    EXPECT_FLOAT_EQ(out.color[2], 0.25f);
    EXPECT_FLOAT_EQ(out.opacity, 0.6f);
    EXPECT_FLOAT_EQ(out.center_x, 0.4f);
    EXPECT_FLOAT_EQ(out.center_y, 0.6f);
    EXPECT_FLOAT_EQ(out.height, 0.2f);
    EXPECT_FLOAT_EQ(out.rotation_degrees, -15.0f);
    EXPECT_EQ(out.tile, 1);
    EXPECT_FLOAT_EQ(out.tile_spacing, 0.3f);

    GlWatermarkResetConfig();
    out = GlWatermarkConfig{};
    out.struct_size = sizeof(GlWatermarkConfig);
    ASSERT_EQ(GlWatermarkGetConfig(&out), 0)
        << GlWatermarkLastError();
    EXPECT_EQ(out.enabled, 0);
    EXPECT_STREQ(out.text, "");
}

TEST(Watermark, ConfigureRejectsInvalidConfig)
{
    GlWatermarkResetConfig();

    const auto makeConfig = []() {
        GlWatermarkConfig config{};
        config.struct_size = sizeof(GlWatermarkConfig);
        config.enabled = 1;
        config.text = "TEST";
        config.font_pixel_height = 32;
        config.color[0] = 1.0f;
        config.color[1] = 1.0f;
        config.color[2] = 1.0f;
        config.opacity = 0.5f;
        config.center_x = 0.5f;
        config.center_y = 0.5f;
        config.height = 0.2f;
        config.rotation_degrees = -30.0f;
        config.tile = 0;
        config.tile_spacing = 0.25f;
        config.backend = GL_GPU_BACKEND_ANIME4K;
        return config;
    };

    EXPECT_EQ(GlWatermarkConfigure(nullptr), -1);

    GlWatermarkConfig config = makeConfig();
    config.struct_size = 4;
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);
    EXPECT_NE(std::string(GlWatermarkLastError()).find("struct size"),
              std::string::npos);

    config = makeConfig();
    config.text = nullptr;
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    config = makeConfig();
    config.text = "";
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    config = makeConfig();
    config.font_pixel_height = 4;
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    config = makeConfig();
    config.color[0] = 2.0f;
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    config = makeConfig();
    config.opacity = 0.0f;
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    config = makeConfig();
    config.center_x = 2.0f;
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    config = makeConfig();
    config.height = 0.0f;
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    config = makeConfig();
    config.tile = 2;
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    config = makeConfig();
    config.tile_spacing = -1.0f;
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    config = makeConfig();
    config.text = "\xE6\xB0\xB4\xE5\x8D\xB0";
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    const std::string longText(129, 'A');
    config = makeConfig();
    config.text = longText.c_str();
    EXPECT_EQ(GlWatermarkConfigure(&config), -1);

    GlWatermarkResetConfig();
}

TEST(Watermark, GpuWatermarkWhenRequested)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 64;
    const int height = 64;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 64);
    for (size_t i = 3; i < src.size(); i += 4) {
        src[i] = 255;
    }
    std::vector<unsigned char> dst(src.size(), 0);

    GlWatermarkConfig config{};
    config.struct_size = sizeof(GlWatermarkConfig);
    config.enabled = 1;
    config.text = "TEST";
    config.font_pixel_height = 64;
    config.color[0] = 1.0f;
    config.color[1] = 1.0f;
    config.color[2] = 1.0f;
    config.opacity = 1.0f;
    config.center_x = 0.5f;
    config.center_y = 0.5f;
    config.height = 0.5f;
    config.rotation_degrees = 0.0f;
    config.tile = 0;
    config.tile_spacing = 0.0f;
    config.backend = GL_GPU_BACKEND_ANIME4K;
    ASSERT_EQ(GlWatermarkConfigure(&config), 0)
        << GlWatermarkLastError();

    ASSERT_EQ(GlWatermark(src.data(), width, height, dst.data()), 0)
        << GlWatermarkLastError();
    EXPECT_NE(src, dst);
    for (size_t i = 3; i < dst.size(); i += 4) {
        EXPECT_EQ(dst[i], 255);
    }

    GlWatermarkResetConfig();
}

TEST(Denoise, GpuDenoiseWhenRequested)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 16;
    const int height = 16;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t offset =
                (static_cast<size_t>(y) * width + x) * 4;
            const unsigned char value =
                static_cast<unsigned char>(((x + y) & 1) ? 220 : 40);
            src[offset + 0] = value;
            src[offset + 1] = value;
            src[offset + 2] = value;
            src[offset + 3] = 255;
        }
    }
    std::vector<unsigned char> dst(src.size(), 0);

    GlDenoiseConfig config{};
    config.struct_size = sizeof(GlDenoiseConfig);
    config.enabled = 1;
    config.mode = GL_DENOISE_BILATERAL_MEDIAN;
    config.backend = GL_GPU_BACKEND_ANIME4K;
    ASSERT_EQ(GlDenoiseConfigure(&config), 0) << GlDenoiseLastError();

    ASSERT_EQ(GlDenoise(src.data(), width, height, dst.data()), 0)
        << GlDenoiseLastError();
    EXPECT_TRUE(ContainsNonZero(dst));
    EXPECT_NE(src, dst);
    for (size_t i = 3; i < dst.size(); i += 4) {
        EXPECT_EQ(dst[i], 255);
    }

    GlDenoiseResetConfig();
}

// ImDenoise mirrors ImScale: RGBA buffers above 1080p go through the GPU
// (Anime4K bilateral denoise) and fall back to the CPU filter on failure.
TEST(Denoise, ImDenoiseGpuAbove1080pWhenRequested)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 2048;   // 2048*1152 > 1920*1080 -> GPU path
    const int height = 1152;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 0);
    for (size_t i = 0; i < src.size(); ++i) {
        src[i] = static_cast<unsigned char>((i * 29 + 11) & 0xFF);
    }
    for (size_t i = 3; i < src.size(); i += 4) {
        src[i] = 255;
    }
    std::vector<unsigned char> dst(src.size(), 0);

    // algorithm 1 = legacy average -> GL_DENOISE_BILATERAL_MEAN
    EXPECT_EQ(Image::ImDenoise(width, height, IMAGE_FORMAT_RGBA,
        src.data(), dst.data(), 1), 0);
    EXPECT_TRUE(ContainsNonZero(dst));
    EXPECT_NE(src, dst);
    for (size_t i = 3; i < dst.size(); i += 4) {
        EXPECT_EQ(dst[i], 255);
    }

    // algorithm 3 = gaussian has no GPU equivalent: always the CPU filter.
    std::vector<unsigned char> dstCpu(src.size(), 0);
    EXPECT_EQ(Image::ImDenoise(width, height, IMAGE_FORMAT_RGBA,
        src.data(), dstCpu.data(), 3), 0);
    EXPECT_TRUE(ContainsNonZero(dstCpu));
}

// Small RGBA buffers stay on the CPU filter (below the 1080p threshold).
TEST(Denoise, ImDenoiseSmallStaysCpu)
{
    const int width = 64;
    const int height = 64;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 0);
    for (size_t i = 0; i < src.size(); ++i) {
        src[i] = static_cast<unsigned char>((i * 13 + 7) & 0xFF);
    }
    for (size_t i = 3; i < src.size(); i += 4) {
        src[i] = 255;
    }
    std::vector<unsigned char> dst(src.size(), 0);

    EXPECT_EQ(Image::ImDenoise(width, height, IMAGE_FORMAT_RGBA,
        src.data(), dst.data(), 2), 0);
    EXPECT_TRUE(ContainsNonZero(dst));

    // Unknown algorithm is rejected.
    std::vector<unsigned char> dstBad(src.size(), 0);
    EXPECT_EQ(Image::ImDenoise(width, height, IMAGE_FORMAT_RGBA,
        src.data(), dstBad.data(), 99), -1);
}

TEST(Restore, ConfigureRejectsInvalidConfig)
{
    GlRestoreResetConfig();

    GlRestoreConfig config{};
    config.struct_size = sizeof(GlRestoreConfig);
    EXPECT_EQ(GlRestoreConfigure(nullptr), -1);

    config.struct_size = 4;
    EXPECT_EQ(GlRestoreConfigure(&config), -1);
    EXPECT_NE(std::string(GlRestoreLastError()).find("struct size"),
              std::string::npos);
    config.struct_size = sizeof(GlRestoreConfig);

    config.enabled = 1;
    config.mode = GL_RESTORE_OFF;
    EXPECT_EQ(GlRestoreConfigure(&config), -1);
    EXPECT_NE(std::string(GlRestoreLastError()).find("without"),
              std::string::npos);

    config.mode = static_cast<GlRestoreMode>(99);
    EXPECT_EQ(GlRestoreConfigure(&config), -1);
    EXPECT_NE(std::string(GlRestoreLastError()).find("mode"),
              std::string::npos);

    config.mode = GL_RESTORE_CNN_M;
    config.backend = static_cast<GlGpuBackend>(99);
    EXPECT_EQ(GlRestoreConfigure(&config), -1);
    EXPECT_NE(std::string(GlRestoreLastError()).find("backend"),
              std::string::npos);

    config.backend = GL_GPU_BACKEND_ANIME4K;
    config.max_texture_mb = -1;
    EXPECT_EQ(GlRestoreConfigure(&config), -1);
    EXPECT_NE(std::string(GlRestoreLastError()).find("max_texture_mb"),
              std::string::npos);

    config.max_texture_mb = 0;
    config.chain = "NoSuchRestoreShader";
    EXPECT_EQ(GlRestoreConfigure(&config), -1);
    EXPECT_NE(std::string(GlRestoreLastError()).find("unknown shader"),
              std::string::npos);

    config.chain = "Anime4K_Restore_CNN_M";
    ASSERT_EQ(GlRestoreConfigure(&config), 0) << GlRestoreLastError();

    GlRestoreConfig out{};
    out.struct_size = sizeof(GlRestoreConfig);
    ASSERT_EQ(GlRestoreGetConfig(&out), 0) << GlRestoreLastError();
    EXPECT_EQ(out.enabled, 1);
    EXPECT_EQ(out.mode, GL_RESTORE_CNN_M);
    EXPECT_STREQ(out.chain, "Anime4K_Restore_CNN_M.glsl");

    GlRestoreResetConfig();
    GlRestoreConfig reset{};
    reset.struct_size = sizeof(GlRestoreConfig);
    ASSERT_EQ(GlRestoreGetConfig(&reset), 0);
    EXPECT_EQ(reset.enabled, 0);
    EXPECT_EQ(reset.mode, GL_RESTORE_OFF);
    EXPECT_STREQ(reset.chain, "");
}

TEST(Restore, ShadersAvailable)
{
    EXPECT_TRUE(GlRestoreIsAvailable()) << GlRestoreLastError();
}

TEST(Restore, GpuRestoreWhenRequested)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 16;
    const int height = 16;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t offset =
                (static_cast<size_t>(y) * width + x) * 4;
            const unsigned char value =
                static_cast<unsigned char>(((x + y) & 1) ? 220 : 40);
            src[offset + 0] = value;
            src[offset + 1] = value;
            src[offset + 2] = value;
            src[offset + 3] = 255;
        }
    }
    std::vector<unsigned char> dst(src.size(), 0);

    GlRestoreConfig config{};
    config.struct_size = sizeof(GlRestoreConfig);
    config.enabled = 1;
    config.mode = GL_RESTORE_CNN_M;
    config.backend = GL_GPU_BACKEND_ANIME4K;
    ASSERT_EQ(GlRestoreConfigure(&config), 0) << GlRestoreLastError();

    ASSERT_EQ(GlRestore(src.data(), width, height, dst.data()), 0)
        << GlRestoreLastError();
    EXPECT_TRUE(ContainsNonZero(dst));
    EXPECT_NE(src, dst);
    for (size_t i = 3; i < dst.size(); i += 4) {
        EXPECT_EQ(dst[i], 255);
    }

    GlRestoreResetConfig();
}

// The app UI spawns a brand-new worker thread for every "Start" click while
// the main thread keeps its own GLFW context current. Mimic that here: each
// run executes GlRestore on a fresh thread, repeated back to back.
// The headless context (hidden GLFW window) is created on this long-lived
// thread first — exactly like the app's main-thread initialization. A hidden
// window created on a short-lived worker thread breaks every later
// wglMakeCurrent once that thread exits (WGL error 200).
TEST(Restore, RepeatedRunsOnFreshThreads)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    ASSERT_EQ(GlInitHeadless(), 0);

    GlSetDebugEnabled(true);   // capture GLFW error callbacks into gl_debug.log

    GlRestoreConfig config{};
    config.struct_size = sizeof(GlRestoreConfig);
    config.enabled = 1;
    config.mode = GL_RESTORE_CNN_M;
    config.backend = GL_GPU_BACKEND_ANIME4K;
    config.debug_log = 1;   // capture GLFW error callbacks into gl_debug.log
    ASSERT_EQ(GlRestoreConfigure(&config), 0) << GlRestoreLastError();

    const int width = 32;
    const int height = 32;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 0);
    for (size_t i = 0; i < src.size(); ++i) {
        src[i] = static_cast<unsigned char>((i * 31 + 17) & 0xFF);
    }

    for (int run = 0; run < 10; ++run) {
        SCOPED_TRACE(run);
        std::vector<unsigned char> dst(src.size(), 0);
        int result = -99;
        std::string error;
        std::thread worker([&]() {
            result = GlRestore(src.data(), width, height, dst.data());
            error = GlRestoreLastError();
        });
        worker.join();
        EXPECT_EQ(result, 0) << "run " << run << ": " << error;
    }

    GlRestoreResetConfig();
}

TEST(Deblur, ConfigureRejectsInvalidConfig)
{
    GlDeblurResetConfig();

    GlDeblurConfig config{};
    config.struct_size = sizeof(GlDeblurConfig);
    EXPECT_EQ(GlDeblurConfigure(nullptr), -1);

    config.struct_size = 4;
    EXPECT_EQ(GlDeblurConfigure(&config), -1);
    EXPECT_NE(std::string(GlDeblurLastError()).find("struct size"),
              std::string::npos);
    config.struct_size = sizeof(GlDeblurConfig);

    config.enabled = 1;
    config.mode = GL_DEBLUR_OFF;
    EXPECT_EQ(GlDeblurConfigure(&config), -1);
    EXPECT_NE(std::string(GlDeblurLastError()).find("without"),
              std::string::npos);

    config.mode = static_cast<GlDeblurMode>(99);
    EXPECT_EQ(GlDeblurConfigure(&config), -1);
    EXPECT_NE(std::string(GlDeblurLastError()).find("mode"),
              std::string::npos);

    config.mode = GL_DEBLUR_ORIGINAL;
    config.backend = static_cast<GlGpuBackend>(99);
    EXPECT_EQ(GlDeblurConfigure(&config), -1);
    EXPECT_NE(std::string(GlDeblurLastError()).find("backend"),
              std::string::npos);

    config.backend = GL_GPU_BACKEND_ANIME4K;
    config.max_texture_mb = -1;
    EXPECT_EQ(GlDeblurConfigure(&config), -1);
    EXPECT_NE(std::string(GlDeblurLastError()).find("max_texture_mb"),
              std::string::npos);

    config.max_texture_mb = 0;
    config.chain = "NoSuchDeblurShader";
    EXPECT_EQ(GlDeblurConfigure(&config), -1);
    EXPECT_NE(std::string(GlDeblurLastError()).find("unknown shader"),
              std::string::npos);

    config.chain = "Anime4K_Deblur_Original";
    ASSERT_EQ(GlDeblurConfigure(&config), 0) << GlDeblurLastError();

    GlDeblurConfig out{};
    out.struct_size = sizeof(GlDeblurConfig);
    ASSERT_EQ(GlDeblurGetConfig(&out), 0) << GlDeblurLastError();
    EXPECT_EQ(out.enabled, 1);
    EXPECT_EQ(out.mode, GL_DEBLUR_ORIGINAL);
    EXPECT_STREQ(out.chain, "Anime4K_Deblur_Original.glsl");

    GlDeblurResetConfig();
    GlDeblurConfig reset{};
    reset.struct_size = sizeof(GlDeblurConfig);
    ASSERT_EQ(GlDeblurGetConfig(&reset), 0);
    EXPECT_EQ(reset.enabled, 0);
    EXPECT_EQ(reset.mode, GL_DEBLUR_OFF);
    EXPECT_STREQ(reset.chain, "");
}

TEST(Deblur, ShadersAvailable)
{
    EXPECT_TRUE(GlDeblurIsAvailable()) << GlDeblurLastError();
}

TEST(Deblur, GpuDeblurWhenRequested)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 16;
    const int height = 16;
    // The deblur filters are edge-adaptive and leave perfectly sharp edges
    // (pure checkerboards) untouched, so use a noisy pattern that offers
    // soft transitions to sharpen.
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 0);
    for (size_t i = 0; i < src.size(); ++i) {
        src[i] = static_cast<unsigned char>((i * 31 + 17) & 0xFF);
    }
    for (size_t i = 3; i < src.size(); i += 4) {
        src[i] = 255;
    }
    std::vector<unsigned char> dst(src.size(), 0);

    GlDeblurConfig config{};
    config.struct_size = sizeof(GlDeblurConfig);
    config.enabled = 1;
    config.mode = GL_DEBLUR_DOG;
    config.backend = GL_GPU_BACKEND_ANIME4K;
    ASSERT_EQ(GlDeblurConfigure(&config), 0) << GlDeblurLastError();

    ASSERT_EQ(GlDeblur(src.data(), width, height, dst.data()), 0)
        << GlDeblurLastError();
    EXPECT_TRUE(ContainsNonZero(dst));
    EXPECT_NE(src, dst);
    for (size_t i = 3; i < dst.size(); i += 4) {
        EXPECT_EQ(dst[i], 255);
    }

    GlDeblurResetConfig();
}

TEST(Denoise, GpuCustomUpscaleChainRejectsSizeChange)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 8;
    const int height = 8;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 127);
    std::vector<unsigned char> dst(src.size(), 0);

    GlDenoiseConfig config{};
    config.struct_size = sizeof(GlDenoiseConfig);
    config.enabled = 1;
    config.chain = "Anime4K_3DGraphics_Upscale_x2_US";
    config.backend = GL_GPU_BACKEND_ANIME4K;
    ASSERT_EQ(GlDenoiseConfigure(&config), 0) << GlDenoiseLastError();

    EXPECT_EQ(GlDenoise(src.data(), width, height, dst.data()), -1);
    EXPECT_NE(std::string(GlDenoiseLastError()).find("size"),
              std::string::npos);

    GlDenoiseResetConfig();
}

TEST(VideoPost, GpuPostProcessWhenRequested)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 12;
    const int height = 10;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t offset =
                (static_cast<size_t>(y) * width + x) * 4;
            src[offset + 0] = static_cast<unsigned char>(x * 16);
            src[offset + 1] = static_cast<unsigned char>(y * 20);
            src[offset + 2] = static_cast<unsigned char>((x + y) * 10);
            src[offset + 3] = 255;
        }
    }
    std::vector<unsigned char> dst(src.size(), 0);

    GlVideoPostConfig config{};
    config.struct_size = sizeof(GlVideoPostConfig);
    config.enabled = 1;
    config.denoise = GL_DENOISE_BILATERAL_MEAN;
    config.sharpen = GL_SHARPEN_DEBLUR_ORIGINAL;
    config.process = GL_PROCESS_GRAYSCALE;
    config.backend = GL_GPU_BACKEND_ANIME4K;
    ASSERT_EQ(GlVideoPostProcessConfigure(&config), 0)
        << GlVideoPostProcessLastError();

    ASSERT_EQ(GlVideoPostProcess(src.data(), width, height, dst.data()), 0)
        << GlVideoPostProcessLastError();
    EXPECT_TRUE(ContainsNonZero(dst));
    for (size_t i = 0; i < dst.size(); i += 4) {
        EXPECT_LE(std::abs(static_cast<int>(dst[i + 0]) -
                           static_cast<int>(dst[i + 1])), 2);
        EXPECT_LE(std::abs(static_cast<int>(dst[i + 1]) -
                           static_cast<int>(dst[i + 2])), 2);
        EXPECT_EQ(dst[i + 3], 255);
    }

    GlVideoPostProcessResetConfig();
}

TEST(VideoPost, GpuProcessStageWhenRequested)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 8;
    const int height = 8;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 255);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t offset =
                (static_cast<size_t>(y) * width + x) * 4;
            src[offset + 0] = static_cast<unsigned char>(x * 30);
            src[offset + 1] = static_cast<unsigned char>(y * 30);
            src[offset + 2] = static_cast<unsigned char>((x + y) * 15);
            src[offset + 3] = 255;
        }
    }
    std::vector<unsigned char> dst(src.size(), 0);

    GlVideoPostConfig config{};
    config.struct_size = sizeof(GlVideoPostConfig);
    config.enabled = 1;
    config.process = GL_PROCESS_GRAYSCALE;
    config.backend = GL_GPU_BACKEND_ANIME4K;
    ASSERT_EQ(GlVideoPostProcessConfigure(&config), 0)
        << GlVideoPostProcessLastError();

    ASSERT_EQ(GlVideoPostProcess(src.data(), width, height, dst.data()), 0)
        << GlVideoPostProcessLastError();
    EXPECT_NE(src, dst);
    for (size_t i = 0; i < dst.size(); i += 4) {
        EXPECT_LE(std::abs(static_cast<int>(dst[i + 0]) -
                           static_cast<int>(dst[i + 1])), 2);
        EXPECT_LE(std::abs(static_cast<int>(dst[i + 1]) -
                           static_cast<int>(dst[i + 2])), 2);
    }

    GlVideoPostProcessResetConfig();
}

TEST(VideoPost, GpuLegacyProcessShaderWhenRequested)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 8;
    const int height = 8;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t offset =
                (static_cast<size_t>(y) * width + x) * 4;
            src[offset + 0] = static_cast<unsigned char>(60 + x * 20);
            src[offset + 1] = static_cast<unsigned char>(80 + y * 20);
            src[offset + 2] = static_cast<unsigned char>(100 + (x + y) * 8);
            src[offset + 3] = 255;
        }
    }
    std::vector<unsigned char> dst(src.size(), 0);

    GlVideoPostConfig config{};
    config.struct_size = sizeof(GlVideoPostConfig);
    config.enabled = 1;
    config.process = GL_PROCESS_CARTOON;
    config.backend = GL_GPU_BACKEND_ANIME4K;
    ASSERT_EQ(GlVideoPostProcessConfigure(&config), 0)
        << GlVideoPostProcessLastError();

    EXPECT_EQ(GlVideoPostProcess(src.data(), width, height, dst.data()), 0)
        << GlVideoPostProcessLastError();

    GlVideoPostProcessResetConfig();
}

TEST(VideoPost, GpuCustomChainWhenRequested)
{
    if (!GpuTestsEnabled()) {
        return;
    }

    const int width = 8;
    const int height = 8;
    std::vector<unsigned char> src(
        static_cast<size_t>(width) * height * 4, 0);
    for (size_t i = 0; i < src.size(); ++i) {
        src[i] = static_cast<unsigned char>((i * 7 + 3) & 0xFF);
    }
    std::vector<unsigned char> dst(src.size(), 0);

    GlVideoPostConfig config{};
    config.struct_size = sizeof(GlVideoPostConfig);
    config.enabled = 1;
    config.chain = "Anime4K_Clamp_Highlights";
    config.backend = GL_GPU_BACKEND_ANIME4K;
    ASSERT_EQ(GlVideoPostProcessConfigure(&config), 0)
        << GlVideoPostProcessLastError();

    EXPECT_EQ(GlVideoPostProcess(src.data(), width, height, dst.data()), 0)
        << GlVideoPostProcessLastError();

    GlVideoPostProcessResetConfig();
}
