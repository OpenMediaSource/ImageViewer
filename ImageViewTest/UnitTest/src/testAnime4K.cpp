#include "test.h"
#include "anime4k_shader.h"
#include "glheadless.h"
#include "glheadless_anime4k.h"
#include "image.h"
#include "imageformat.h"
#include "imagedefines.h"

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
        { "OUTPUT.w", "MAIN.w", "/", "1.2", ">",
          "OUTPUT.h", "MAIN.h", "/", "1.2", ">", "*" },
        lookup, value, error)) << error;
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

TEST(Anime4K, ShaderAssetsAreAvailable)
{
    EXPECT_TRUE(GlAnime4KIsAvailable()) << GlAnime4KLastError();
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

    GlShutdownHeadless();
#ifdef _WIN32
    _putenv_s("IMAGEVIEW_ANIME4K_PRESET", "off");
#else
    setenv("IMAGEVIEW_ANIME4K_PRESET", "off", 1);
#endif
    GlAnime4KResetConfig();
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
