#include "test.h"
#include "anime4k_shader.h"
#include "glformattrans.h"
#include "glheadless.h"
#include "gldenoise.h"
#include "glpostprocess.h"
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

extern int BayerBilinear(const unsigned char* bayer, unsigned char* rgb,
                         int sx, int sy, int tile);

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
        "fast-a", "fast-b", "fast-c", "hq-a", "hq-b", "hq-c",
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

        EXPECT_EQ(GlFormatConvert(src, IMAGE_FORMAT_BGR24, 1, 1, dst), 0)
            << GlFormatLastError();
        EXPECT_EQ(dst[0], 30);
        EXPECT_EQ(dst[1], 20);
        EXPECT_EQ(dst[2], 10);
        EXPECT_EQ(dst[3], 255);
    }

    GlMakeHeadlessNotCurrent();
    GlShutdownHeadless();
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
                                  gpu.data()),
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
                                  width, height, reference.data()),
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
                          width, height, gpu.data()),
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
                                  gpu.data()),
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

        EXPECT_EQ(GlFormatConvert(src, IMAGE_FORMAT_BGR24, 1, 1, dst), 0)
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
                                  srcW, srcH, rgba.data()),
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
