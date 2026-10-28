#include "test.h"
#include "anime4k_shader.h"
#include "glformattrans.h"
#include "glheadless.h"
#include "glscale.h"
#include "image.h"
#include "imageformat.h"
#include "imagedefines.h"

#include <glad/glad.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Format;

namespace {

Anime4K::SizeLookup MakeLookup(
    const std::unordered_map<std::string, std::pair<int, int>>& sizes)
{
    return [&sizes](const std::string& name, int& width, int& height) -> bool {
        auto it = sizes.find(name);
        if (it == sizes.end()) {
            return false;
        }
        width = it->second.first;
        height = it->second.second;
        return true;
    };
}

class ScopedAnime4KPreset
{
public:
    explicit ScopedAnime4KPreset(const char* preset)
    {
        const char* previous = std::getenv("IMAGEVIEW_ANIME4K_PRESET");
        if (previous != nullptr) {
            previous_ = previous;
        }
        Apply(preset);
    }

    ~ScopedAnime4KPreset()
    {
        Apply(previous_.empty() ? "off" : previous_.c_str());
    }

    ScopedAnime4KPreset(const ScopedAnime4KPreset&) = delete;
    ScopedAnime4KPreset& operator=(const ScopedAnime4KPreset&) = delete;

private:
    static void Apply(const char* preset)
    {
#ifdef _WIN32
        _putenv_s("IMAGEVIEW_ANIME4K_PRESET", preset);
#else
        setenv("IMAGEVIEW_ANIME4K_PRESET", preset, 1);
#endif
        GlAnime4KResetConfig();
    }

    std::string previous_;
};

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

TEST(Anime4K, ParseMultiPassDirectives)
{
    const std::string text =
        "//!DESC first\n"
        "//!HOOK MAIN\n"
        "//!BIND HOOKED\n"
        "//!SAVE MAIN\n"
        "//!WIDTH OUTPUT.w 2 /\n"
        "//!HEIGHT OUTPUT.h 2 /\n"
        "//!COMPONENTS 4\n"
        "vec4 hook() { return vec4(1.0); }\n"
        "//!DESC second\n"
        "//!HOOK PREKERNEL\n"
        "//!BIND HOOKED\n"
        "//!BIND STATSMAX\n"
        "vec4 hook() { return HOOKED_tex(HOOKED_pos); }\n";

    Anime4K::ShaderFile file;
    std::string error;
    ASSERT_TRUE(Anime4K::ParseShaderText(text, "test.glsl", file, error))
        << error;
    ASSERT_EQ(file.passes.size(), 2u);

    EXPECT_EQ(file.passes[0].hook, "MAIN");
    ASSERT_EQ(file.passes[0].binds.size(), 1u);
    EXPECT_EQ(file.passes[0].binds[0], "HOOKED");
    EXPECT_EQ(file.passes[0].save, "MAIN");
    EXPECT_EQ(file.passes[0].components, 4);
    EXPECT_EQ(file.passes[0].width,
              (std::vector<std::string>{ "OUTPUT.w", "2", "/" }));
    EXPECT_NE(file.passes[0].code.find("vec4 hook()"), std::string::npos);

    EXPECT_EQ(file.passes[1].hook, "PREKERNEL");
    ASSERT_EQ(file.passes[1].binds.size(), 2u);
    EXPECT_EQ(file.passes[1].binds[1], "STATSMAX");
    EXPECT_TRUE(file.passes[1].save.empty());
}

TEST(Anime4K, ParseIgnoresPreambleAndUnknownDirectives)
{
    const std::string text =
        "// SPDX-License-Identifier: MIT\n"
        "#define PREAMBLE_CODE 1\n"
        "//!DESC first\n"
        "//!HOOK MAIN\n"
        "//!BIND HOOKED\n"
        "//!UNKNOWN ignored\n"
        "vec4 hook() { return HOOKED_tex(HOOKED_pos); }\n";

    Anime4K::ShaderFile file;
    std::string error;
    ASSERT_TRUE(Anime4K::ParseShaderText(text, "test.glsl", file, error))
        << error;
    ASSERT_EQ(file.passes.size(), 1u);
    EXPECT_EQ(file.name, "test.glsl");

    const Anime4K::Pass& pass = file.passes[0];
    EXPECT_EQ(pass.name, "test.glsl");
    EXPECT_EQ(pass.index, 0);
    EXPECT_EQ(pass.hook, "MAIN");
    EXPECT_EQ(pass.components, 4);
    EXPECT_TRUE(pass.save.empty());
    EXPECT_TRUE(pass.width.empty());
    EXPECT_TRUE(pass.height.empty());
    EXPECT_TRUE(pass.when.empty());
    EXPECT_EQ(pass.code.find("PREAMBLE_CODE"), std::string::npos);
    EXPECT_EQ(pass.code.find("UNKNOWN"), std::string::npos);
    EXPECT_NE(pass.code.find("HOOKED_tex"), std::string::npos);

    ASSERT_EQ(file.warnings.size(), 2u);
    EXPECT_NE(file.warnings[0].find("code before first //!DESC"),
              std::string::npos);
    EXPECT_NE(file.warnings[1].find("unknown directive 'UNKNOWN'"),
              std::string::npos);
}

TEST(Anime4K, ParseHandlesUtf8Bom)
{
    const std::string text =
        "\xEF\xBB\xBF//!DESC first\n"
        "//!HOOK MAIN\n"
        "vec4 hook() { return vec4(1.0); }\n";

    Anime4K::ShaderFile file;
    std::string error;
    ASSERT_TRUE(Anime4K::ParseShaderText(text, "bom.glsl", file, error))
        << error;
    ASSERT_EQ(file.passes.size(), 1u);
    EXPECT_TRUE(file.warnings.empty());
    EXPECT_EQ(file.passes[0].hook, "MAIN");
}

TEST(Anime4K, ParseTreatsDescriptionAsUnknownDirective)
{
    const std::string text =
        "//!DESC first\n"
        "//!DESCRIPTION not a pass separator\n"
        "//!HOOK MAIN\n"
        "vec4 hook() { return vec4(1.0); }\n";

    Anime4K::ShaderFile file;
    std::string error;
    ASSERT_TRUE(Anime4K::ParseShaderText(text, "desc.glsl", file, error))
        << error;
    ASSERT_EQ(file.passes.size(), 1u);
    ASSERT_EQ(file.warnings.size(), 1u);
    EXPECT_NE(file.warnings[0].find("unknown directive 'DESCRIPTION'"),
              std::string::npos);
}

TEST(Anime4K, ParseHandlesCrLf)
{
    const std::string text =
        "//!DESC first\r\n"
        "//!HOOK MAIN\r\n"
        "//!BIND HOOKED\r\n"
        "//!WIDTH MAIN.w 2 *\r\n"
        "//!HEIGHT MAIN.h 2 *\r\n"
        "vec4 hook() { return vec4(1.0); }\r\n";

    Anime4K::ShaderFile file;
    std::string error;
    ASSERT_TRUE(Anime4K::ParseShaderText(text, "crlf.glsl", file, error))
        << error;
    ASSERT_EQ(file.passes.size(), 1u);

    const Anime4K::Pass& pass = file.passes[0];
    EXPECT_EQ(pass.width,
              (std::vector<std::string>{ "MAIN.w", "2", "*" }));
    EXPECT_EQ(pass.height,
              (std::vector<std::string>{ "MAIN.h", "2", "*" }));
    EXPECT_EQ(pass.code.find('\r'), std::string::npos);
}

TEST(Anime4K, ParseRejectsInvalidPasses)
{
    auto expectFailure = [](const std::string& text, const char* expected) {
        Anime4K::ShaderFile file;
        std::string error;
        EXPECT_FALSE(Anime4K::ParseShaderText(
            text, "invalid.glsl", file, error)) << text;
        EXPECT_NE(error.find(expected), std::string::npos)
            << "text: " << text << "\nerror: " << error;
    };

    expectFailure(
        "vec4 hook() { return vec4(0.0); }\n",
        "no passes found");

    expectFailure(
        "//!DESC bad\n"
        "//!HOOK NATIVE\n"
        "vec4 hook() { return vec4(0.0); }\n",
        "unsupported HOOK");

    expectFailure(
        "//!DESC bad\n"
        "//!HOOK MAIN\n"
        "//!BIND\n"
        "vec4 hook() { return vec4(0.0); }\n",
        "empty BIND");

    expectFailure(
        "//!DESC bad\n"
        "//!HOOK MAIN\n"
        "//!SAVE\n"
        "vec4 hook() { return vec4(0.0); }\n",
        "empty SAVE");

    expectFailure(
        "//!DESC bad\n"
        "//!HOOK MAIN\n"
        "//!COMPONENTS 0\n"
        "vec4 hook() { return vec4(0.0); }\n",
        "invalid COMPONENTS");

    expectFailure(
        "//!DESC bad\n"
        "//!HOOK MAIN\n"
        "//!COMPONENTS 5\n"
        "vec4 hook() { return vec4(0.0); }\n",
        "invalid COMPONENTS");

    expectFailure(
        "//!DESC bad\n"
        "//!HOOK MAIN\n"
        "//!BIND HOOKED\n",
        "pass has no shader code");
}

TEST(Anime4K, RpnEvaluatesSizesAndComparisons)
{
    std::unordered_map<std::string, std::pair<int, int>> sizes = {
        { "MAIN", { 640, 360 } },
        { "OUTPUT", { 1280, 720 } },
        { "NATIVE", { 640, 360 } }
    };
    const Anime4K::SizeLookup lookup = MakeLookup(sizes);

    double value = 0.0;
    std::string error;
    ASSERT_TRUE(Anime4K::EvalRpn(
        { "OUTPUT.w", "2", "/" }, lookup, value, error)) << error;
    EXPECT_DOUBLE_EQ(value, 640.0);

    ASSERT_TRUE(Anime4K::EvalRpn(
        { "MAIN.w", "3", "*", "MAIN.h", "2", "*", "+" },
        lookup, value, error)) << error;
    EXPECT_DOUBLE_EQ(value, 2640.0);

    ASSERT_TRUE(Anime4K::EvalRpn(
        { "OUTPUT.w", "MAIN.w", "/", "1.2", ">",
          "OUTPUT.h", "MAIN.h", "/", "1.2", ">", "*" },
        lookup, value, error)) << error;
    EXPECT_DOUBLE_EQ(value, 1.0);

    ASSERT_TRUE(Anime4K::EvalRpn(
        { "MAIN.w", "MAIN.h", ">" }, lookup, value, error)) << error;
    EXPECT_DOUBLE_EQ(value, 1.0);

    ASSERT_TRUE(Anime4K::EvalRpn(
        { "MAIN.w", "MAIN.w", "==" }, lookup, value, error)) << error;
    EXPECT_DOUBLE_EQ(value, 1.0);
}

TEST(Anime4K, RpnRejectsInvalidExpressions)
{
    std::unordered_map<std::string, std::pair<int, int>> sizes = {
        { "MAIN", { 640, 360 } }
    };
    const Anime4K::SizeLookup lookup = MakeLookup(sizes);

    double value = 0.0;
    std::string error;
    EXPECT_FALSE(Anime4K::EvalRpn({ "MAIN.w", "+" }, lookup, value, error));
    EXPECT_FALSE(error.empty());

    error.clear();
    EXPECT_FALSE(Anime4K::EvalRpn({ "MISSING.w" }, lookup, value, error));
    EXPECT_FALSE(error.empty());
}

TEST(Anime4K, RpnRejectsMalformedTokensAndStackStates)
{
    std::unordered_map<std::string, std::pair<int, int>> sizes = {
        { "MAIN", { 640, 360 } }
    };
    const Anime4K::SizeLookup lookup = MakeLookup(sizes);
    double value = 0.0;
    std::string error;

    EXPECT_FALSE(Anime4K::EvalRpn({ "MAIN.w", "0", "/" },
                                  lookup, value, error));
    EXPECT_NE(error.find("division by zero"), std::string::npos);

    error.clear();
    EXPECT_FALSE(Anime4K::EvalRpn({ "MAIN" }, lookup, value, error));
    EXPECT_NE(error.find("invalid RPN token"), std::string::npos);

    error.clear();
    EXPECT_FALSE(Anime4K::EvalRpn({ "MAIN.x" }, lookup, value, error));
    EXPECT_NE(error.find("invalid RPN component"), std::string::npos);

    error.clear();
    EXPECT_FALSE(Anime4K::EvalRpn({ "1", "2" }, lookup, value, error));
    EXPECT_NE(error.find("did not produce one value"), std::string::npos);

    error.clear();
    EXPECT_FALSE(Anime4K::EvalRpn(
        std::vector<std::string>{}, lookup, value, error));
    EXPECT_NE(error.find("did not produce one value"), std::string::npos);
}

TEST(Anime4K, RpnRejectsNonFiniteValues)
{
    std::unordered_map<std::string, std::pair<int, int>> sizes = {
        { "MAIN", { 640, 360 } }
    };
    const Anime4K::SizeLookup lookup = MakeLookup(sizes);
    double value = 0.0;
    std::string error;

    EXPECT_FALSE(Anime4K::EvalRpn({ "nan" }, lookup, value, error));
    EXPECT_NE(error.find("not finite"), std::string::npos);

    error.clear();
    EXPECT_FALSE(Anime4K::EvalRpn({ "inf" }, lookup, value, error));
    EXPECT_NE(error.find("not finite"), std::string::npos);

    error.clear();
    EXPECT_FALSE(Anime4K::EvalRpn(
        { "1e308", "1e308", "*" }, lookup, value, error));
    EXPECT_NE(error.find("not finite"), std::string::npos);
}

TEST(Anime4K, ShaderAssetsAreAvailable)
{
    EXPECT_TRUE(GlAnime4KIsAvailable()) << GlAnime4KLastError();
}

TEST(Anime4K, ScaleRejectsInvalidArguments)
{
    const int srcW = 2;
    const int srcH = 2;
    std::vector<unsigned char> src(
        static_cast<size_t>(srcW) * srcH * 4, 0);
    std::vector<unsigned char> dst(
        static_cast<size_t>(srcW * 4) * (srcH * 4) * 4, 0);

    EXPECT_EQ(GlAnime4KScale(nullptr, srcW, srcH,
                             dst.data(), srcW * 4, srcH * 4),
              -1);
    EXPECT_NE(std::string(GlAnime4KLastError()).find("invalid"),
              std::string::npos);

    EXPECT_EQ(GlAnime4KScale(src.data(), 0, srcH,
                             dst.data(), srcW * 4, srcH * 4),
              -1);
    EXPECT_NE(std::string(GlAnime4KLastError()).find("invalid"),
              std::string::npos);

    EXPECT_EQ(GlAnime4KScale(src.data(), srcW, srcH,
                             nullptr, srcW * 4, srcH * 4),
              -1);
    EXPECT_NE(std::string(GlAnime4KLastError()).find("invalid"),
              std::string::npos);
}

TEST(Anime4K, ScaleRejectsNonExactScaleFactors)
{
    const int srcW = 3;
    const int srcH = 3;
    std::vector<unsigned char> src(
        static_cast<size_t>(srcW) * srcH * 4, 0);
    std::vector<unsigned char> dst(
        static_cast<size_t>(srcW * 3) * (srcH * 3) * 4, 0);

    EXPECT_EQ(GlAnime4KScale(src.data(), srcW, srcH,
                             dst.data(), srcW * 3, srcH * 3),
              -1);
    EXPECT_NE(std::string(GlAnime4KLastError()).find("exact 2x or 4x"),
              std::string::npos);

    EXPECT_EQ(GlAnime4KScale(src.data(), srcW, srcH,
                             dst.data(), srcW * 2, srcH * 3),
              -1);
    EXPECT_NE(std::string(GlAnime4KLastError()).find("exact 2x or 4x"),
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
        ScopedAnime4KPreset preset("off");
        EXPECT_EQ(GlAnime4KScale(src.data(), srcW, srcH,
                                 dst.data(), srcW * 2, srcH * 2),
                  -1);
        EXPECT_NE(std::string(GlAnime4KLastError()).find("disabled"),
                  std::string::npos);
    }

    {
        ScopedAnime4KPreset preset("not-a-preset");
        EXPECT_EQ(GlAnime4KScale(src.data(), srcW, srcH,
                                 dst.data(), srcW * 2, srcH * 2),
                  -1);
        EXPECT_NE(std::string(GlAnime4KLastError()).find("disabled"),
                  std::string::npos);
    }
}

TEST(Anime4K, ImScaleUsesCpuForNonRgbaAndNonExactScale)
{
    ScopedAnime4KPreset preset("fast-a");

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

#ifdef _WIN32
    _putenv_s("IMAGEVIEW_ANIME4K_PRESET", "off");
#else
    setenv("IMAGEVIEW_ANIME4K_PRESET", "off", 1);
#endif
    GlAnime4KResetConfig();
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
        "fast-a", "fast-b", "fast-c", "hq-a", "hq-b", "hq-c",
    };
    for (const char* preset : presets) {
        for (int factor : {2, 4}) {
            SCOPED_TRACE(preset);
            SCOPED_TRACE(factor);
#ifdef _WIN32
            _putenv_s("IMAGEVIEW_ANIME4K_PRESET", preset);
#else
            setenv("IMAGEVIEW_ANIME4K_PRESET", preset, 1);
#endif
            GlAnime4KResetConfig();

            const int dstW = srcW * factor;
            const int dstH = srcH * factor;
            std::vector<unsigned char> dst(
                static_cast<size_t>(dstW) * dstH * 4, 0);
            EXPECT_EQ(GlAnime4KScale(src.data(), srcW, srcH,
                                     dst.data(), dstW, dstH),
                      0) << GlAnime4KLastError();
            EXPECT_STREQ(GlAnime4KLastError(), "");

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

    std::vector<unsigned char> invalidDst(
        static_cast<size_t>(srcW * 3) * (srcH * 3) * 4, 0);
    EXPECT_EQ(GlAnime4KScale(src.data(), srcW, srcH,
                             invalidDst.data(), srcW * 3, srcH * 3),
              -1);
    EXPECT_NE(std::string(GlAnime4KLastError()).find("exact 2x or 4x"),
              std::string::npos);

#ifdef _WIN32
    _putenv_s("IMAGEVIEW_ANIME4K_PRESET", "fast-a");
#else
    setenv("IMAGEVIEW_ANIME4K_PRESET", "fast-a", 1);
#endif
    GlAnime4KResetConfig();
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
    EXPECT_EQ(GlAnime4KScale(opaqueSrc.data(), srcW, srcH,
                             opaqueDst.data(), srcW * 2, srcH * 2),
              0) << GlAnime4KLastError();
    for (size_t i = 3; i < opaqueDst.size(); i += 4) {
        EXPECT_EQ(opaqueDst[i], 255);
    }

    GlShutdownHeadless();
#ifdef _WIN32
    _putenv_s("IMAGEVIEW_ANIME4K_PRESET", "off");
#else
    setenv("IMAGEVIEW_ANIME4K_PRESET", "off", 1);
#endif
    GlAnime4KResetConfig();
}

TEST(Anime4K, GpuStateIsRestored)
{
    const char* runGpu = std::getenv("IMAGEVIEW_RUN_GPU_TESTS");
    if (runGpu == nullptr || std::string(runGpu) != "1") {
        return;
    }

    ScopedAnime4KPreset preset("fast-a");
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

    EXPECT_EQ(GlAnime4KScale(src.data(), srcW, srcH,
                             dst.data(), srcW * 2, srcH * 2),
              0) << GlAnime4KLastError();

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
#ifdef _WIN32
    _putenv_s("IMAGEVIEW_ANIME4K_PRESET", "off");
#else
    setenv("IMAGEVIEW_ANIME4K_PRESET", "off", 1);
#endif
    GlAnime4KResetConfig();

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
        GLFormatConverter converter;
        unsigned char src[3] = { 10, 20, 30 };
        unsigned char dst[4] = { 0, 0, 0, 0 };

        EXPECT_TRUE(converter.Convert(src, IMAGE_FORMAT_BGR24, 1, 1, dst));
        EXPECT_EQ(dst[0], 30);
        EXPECT_EQ(dst[1], 20);
        EXPECT_EQ(dst[2], 10);
        EXPECT_EQ(dst[3], 255);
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
        GLFormatConverter converter;
        unsigned char src[3] = { 1, 2, 3 };
        unsigned char dst[4] = { 0, 0, 0, 0 };

        EXPECT_TRUE(converter.Convert(src, IMAGE_FORMAT_BGR24, 1, 1, dst));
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

    ScopedAnime4KPreset preset("fast-a");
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
        GLFormatConverter converter;
        EXPECT_TRUE(converter.Convert(bgr.data(), IMAGE_FORMAT_BGR24,
                                      srcW, srcH, rgba.data()));
    }

    EXPECT_EQ(GlScaleRgba(rgba.data(), srcW, srcH,
                          scaled.data(), srcW * 2, srcH * 2),
              0) << GlScaleLastError();
    EXPECT_TRUE(ContainsNonZero(scaled));
    for (size_t i = 3; i < scaled.size(); i += 4) {
        EXPECT_EQ(scaled[i], 255);
    }

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
}
