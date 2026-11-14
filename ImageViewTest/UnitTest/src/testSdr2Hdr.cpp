#include "test.h"
#include "glsdr2hdr.h"
#include "imageformat.h"
#include "imageheif.h"
#include "imagedefines.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#ifdef HAS_LIBHEIF
#include <libheif/heif.h>
#endif

using namespace ImageGL;

namespace
{

class ScopedHdrConfig
{
public:
    ScopedHdrConfig()
    {
        GlSdr2HdrConfig previous{};
        previous.struct_size = static_cast<int>(sizeof(GlSdr2HdrConfig));
        if (GlSdr2HdrGetConfig(&previous) == 0) {
            valid_ = true;
            config_ = previous;
        }
    }

    ~ScopedHdrConfig()
    {
        if (valid_) {
            GlSdr2HdrConfigure(&config_);
        } else {
            GlSdr2HdrResetConfig();
        }
    }

    ScopedHdrConfig(const ScopedHdrConfig&) = delete;
    ScopedHdrConfig& operator=(const ScopedHdrConfig&) = delete;

private:
    bool valid_ = false;
    GlSdr2HdrConfig config_{};
};

GlSdr2HdrConfig DefaultSdr2HdrConfig()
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

std::array<uint16_t, 3> ReadPixel(const std::vector<unsigned char>& rgb10,
                                  int index)
{
    std::array<uint16_t, 3> pixel{};
    const size_t offset = static_cast<size_t>(index) * 6;
    for (int channel = 0; channel < 3; ++channel) {
        pixel[channel] = static_cast<uint16_t>(
            rgb10[offset + channel * 2] |
            (rgb10[offset + channel * 2 + 1] << 8));
    }
    return pixel;
}

std::vector<unsigned char> MakeRgb10Gradient(int width, int height)
{
    std::vector<unsigned char> pixels(
        static_cast<size_t>(width) * height * 6);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t offset =
                (static_cast<size_t>(y) * width + x) * 6;
            const uint16_t r = static_cast<uint16_t>(
                128 + (x * 127) / std::max(1, width - 1));
            const uint16_t g = static_cast<uint16_t>(
                256 + (y * 511) / std::max(1, height - 1));
            const uint16_t b = static_cast<uint16_t>(
                512 + ((x + y) * 255) /
                           std::max(1, width + height - 2));
            const uint16_t values[3] = { r, g, b };
            for (int channel = 0; channel < 3; ++channel) {
                pixels[offset + channel * 2] =
                    static_cast<unsigned char>(values[channel] & 0xFFu);
                pixels[offset + channel * 2 + 1] =
                    static_cast<unsigned char>((values[channel] >> 8) & 0xFFu);
            }
        }
    }
    return pixels;
}

class Sdr2HdrTest : public TestBase
{
};

class Sdr2HdrAvifTest : public TestBase
{
protected:
    void SetUp() override
    {
        filename_ = "ImageViewTest_hdr10.avif";
        std::remove(filename_.c_str());
    }

    void TearDown() override
    {
        std::remove(filename_.c_str());
    }

    std::string filename_;
};

} // namespace

TEST_F(Sdr2HdrTest, ConfigValidatesAndRoundTrips)
{
    ScopedHdrConfig restore;

    GlSdr2HdrConfig config = DefaultSdr2HdrConfig();
    ASSERT_EQ(GlSdr2HdrConfigure(&config), 0) << GlSdr2HdrLastError();

    GlSdr2HdrConfig current{};
    current.struct_size = static_cast<int>(sizeof(GlSdr2HdrConfig));
    ASSERT_EQ(GlSdr2HdrGetConfig(&current), 0) << GlSdr2HdrLastError();
    EXPECT_EQ(current.enabled, 1);
    EXPECT_FLOAT_EQ(current.sdr_white_nits, 100.0f);
    EXPECT_FLOAT_EQ(current.diffuse_white_nits, 203.0f);
    EXPECT_FLOAT_EQ(current.peak_nits, 1000.0f);
    EXPECT_FLOAT_EQ(current.highlight_knee, 0.9f);
    EXPECT_FLOAT_EQ(current.highlight_gamma, 2.0f);

    GlSdr2HdrConfig invalid = config;
    invalid.peak_nits = 0.0f;
    EXPECT_EQ(GlSdr2HdrConfigure(&invalid), -1);

    invalid = config;
    invalid.diffuse_white_nits = 1200.0f;
    EXPECT_EQ(GlSdr2HdrConfigure(&invalid), -1);

    invalid = config;
    invalid.highlight_knee = 1.0f;
    EXPECT_EQ(GlSdr2HdrConfigure(&invalid), -1);

    invalid = config;
    invalid.highlight_gamma = 0.0f;
    EXPECT_EQ(GlSdr2HdrConfigure(&invalid), -1);

    GlSdr2HdrResetConfig();
    ASSERT_EQ(GlSdr2HdrGetConfig(&current), 0);
    EXPECT_FLOAT_EQ(current.peak_nits, 1000.0f);
}

TEST_F(Sdr2HdrTest, ConvertsBlackAndWhiteRgba)
{
    if (!GlSdr2HdrIsAvailable()) {
        SkipTest(std::string("HDR GL unavailable: ") + GlSdr2HdrLastError());
        return;
    }

    ScopedHdrConfig restore;
    GlSdr2HdrConfig config = DefaultSdr2HdrConfig();
    ASSERT_EQ(GlSdr2HdrConfigure(&config), 0) << GlSdr2HdrLastError();

    const int width = 2;
    const int height = 1;
    const unsigned char src[] = {
        0, 0, 0, 255,
        255, 255, 255, 255,
    };
    std::vector<unsigned char> dst(GlSdr2HdrConvertOutputSize(width, height), 0);
    ASSERT_EQ(GlSdr2HdrConvert(src, Format::IMAGE_FORMAT_RGBA,
                           width, height, dst.data()),
              0) << GlSdr2HdrLastError();
    ASSERT_EQ(dst.size(), static_cast<size_t>(width) * height * 6);

    const std::array<uint16_t, 3> black = ReadPixel(dst, 0);
    const std::array<uint16_t, 3> white = ReadPixel(dst, 1);
    for (int channel = 0; channel < 3; ++channel) {
        EXPECT_LE(black[channel], 2);
        EXPECT_GE(white[channel], 500);
        EXPECT_LE(white[channel], 1023);
    }
}

TEST_F(Sdr2HdrTest, PreservesTopDownOrientation)
{
    if (!GlSdr2HdrIsAvailable()) {
        SkipTest(std::string("HDR GL unavailable: ") + GlSdr2HdrLastError());
        return;
    }

    ScopedHdrConfig restore;
    GlSdr2HdrConfig config = DefaultSdr2HdrConfig();
    ASSERT_EQ(GlSdr2HdrConfigure(&config), 0) << GlSdr2HdrLastError();

    const int width = 2;
    const int height = 2;
    const unsigned char src[] = {
        255, 0, 0, 255,       // top-left: red
        0, 255, 0, 255,       // top-right: green
        0, 0, 255, 255,       // bottom-left: blue
        255, 255, 255, 255,   // bottom-right: white
    };
    std::vector<unsigned char> dst(
        GlSdr2HdrConvertOutputSize(width, height), 0);
    ASSERT_EQ(GlSdr2HdrConvert(src, Format::IMAGE_FORMAT_RGBA,
                           width, height, dst.data()),
              0) << GlSdr2HdrLastError();

    const std::array<uint16_t, 3> topLeft = ReadPixel(dst, 0);
    const std::array<uint16_t, 3> topRight = ReadPixel(dst, 1);
    const std::array<uint16_t, 3> bottomLeft = ReadPixel(dst, 2);
    const std::array<uint16_t, 3> bottomRight = ReadPixel(dst, 3);

    EXPECT_GT(topLeft[0], topLeft[1]);
    EXPECT_GT(topLeft[0], topLeft[2]);
    EXPECT_GT(topRight[1], topRight[0]);
    EXPECT_GT(topRight[1], topRight[2]);
    EXPECT_GT(bottomLeft[2], bottomLeft[0]);
    EXPECT_GT(bottomLeft[2], bottomLeft[1]);
    for (int channel = 0; channel < 3; ++channel) {
        EXPECT_GE(bottomRight[channel], 500);
    }
}

TEST_F(Sdr2HdrTest, RejectsInvalidArgumentsAndDisabledConfig)
{
    ScopedHdrConfig restore;

    const unsigned char src[4] = { 0, 0, 0, 255 };
    unsigned char dst[6] = {};
    EXPECT_EQ(GlSdr2HdrConvert(nullptr, Format::IMAGE_FORMAT_RGBA, 1, 1, dst), -1);
    EXPECT_EQ(GlSdr2HdrConvert(src, Format::IMAGE_FORMAT_RGBA, 1, 1, nullptr), -1);
    EXPECT_EQ(GlSdr2HdrConvert(src, 5, 0, 1, dst), -1);

    GlSdr2HdrConfig config = DefaultSdr2HdrConfig();
    config.enabled = 0;
    ASSERT_EQ(GlSdr2HdrConfigure(&config), 0);
    EXPECT_EQ(GlSdr2HdrConvert(src, Format::IMAGE_FORMAT_RGBA, 1, 1, dst), -1);
    EXPECT_NE(std::string(GlSdr2HdrLastError()).find("disabled"),
              std::string::npos);

    EXPECT_EQ(GlSdr2HdrConvertOutputSize(0, 10), 0u);
    EXPECT_EQ(GlSdr2HdrConvertOutputSize(-1, 10), 0u);
    EXPECT_EQ(GlSdr2HdrConvertOutputSize(3, 4), 3u * 4u * 6u);
}

TEST_F(Sdr2HdrAvifTest, WritesReadableHdr10Avif)
{
    if (!HeifHdrWriteSupported()) {
        SkipTest(std::string("HDR AVIF unavailable: ") + HeifHdrLastError());
        return;
    }

    const int width = 4;
    const int height = 4;
    const std::vector<unsigned char> graph =
        MakeRgb10Gradient(width, height);

    HeifHdrWriteOptions options{};
    options.struct_size = static_cast<int>(sizeof(HeifHdrWriteOptions));
    options.quality = 90;
    options.speed = 6;
    options.threads = 0;
    options.full_chroma = 1;
    options.peak_nits = 1000.0;
    options.min_nits = 0.005;

    ASSERT_EQ(HeifWriteHdrAvif(filename_.c_str(), width, height,
                               graph.data(), &options),
              IMAGE_ERROR_OK) << HeifHdrLastError();

    Image::ImageBuffer decoded;
    ASSERT_EQ(HeifRead(filename_.c_str(), decoded), IMAGE_ERROR_OK);
    EXPECT_EQ(decoded.width, width);
    EXPECT_EQ(decoded.height, height);
    EXPECT_EQ(decoded.channels, 4);
    EXPECT_TRUE(decoded.Valid());

    // The read path must tone map PQ instead of bit-truncating it: low PQ
    // codes stay near black while the highlight reaches near white.
    unsigned char minValue = 255;
    unsigned char maxValue = 0;
    for (int y = 0; y < decoded.height; ++y) {
        const unsigned char* row =
            decoded.data + static_cast<size_t>(y) * decoded.stride;
        for (int x = 0; x < decoded.width; ++x) {
            for (int channel = 0; channel < 3; ++channel) {
                const unsigned char value =
                    row[static_cast<size_t>(x) * decoded.channels + channel];
                minValue = std::min(minValue, value);
                maxValue = std::max(maxValue, value);
            }
        }
    }
    EXPECT_LT(minValue, 16);
    EXPECT_GT(maxValue, 200);
    EXPECT_GT(static_cast<int>(maxValue) - static_cast<int>(minValue), 150);

#ifdef HAS_LIBHEIF
    heif_context* ctx = heif_context_alloc();
    ASSERT_NE(ctx, nullptr);
    heif_error result = heif_context_read_from_file(
        ctx, filename_.c_str(), nullptr);
    ASSERT_EQ(result.code, heif_error_Ok) << result.message;

    heif_image_handle* handle = nullptr;
    result = heif_context_get_primary_image_handle(ctx, &handle);
    ASSERT_EQ(result.code, heif_error_Ok) << result.message;
    EXPECT_EQ(heif_image_handle_get_luma_bits_per_pixel(handle), 10);

    heif_color_profile_nclx* nclx = nullptr;
    result = heif_image_handle_get_nclx_color_profile(handle, &nclx);
    ASSERT_EQ(result.code, heif_error_Ok) << result.message;
    ASSERT_NE(nclx, nullptr);
    EXPECT_EQ(nclx->color_primaries,
              heif_color_primaries_ITU_R_BT_2020_2_and_2100_0);
    EXPECT_EQ(nclx->transfer_characteristics,
              heif_transfer_characteristic_ITU_R_BT_2100_0_PQ);
    EXPECT_EQ(nclx->matrix_coefficients,
              heif_matrix_coefficients_ITU_R_BT_2020_2_non_constant_luminance);
    EXPECT_EQ(nclx->full_range_flag, 1u);
    heif_nclx_color_profile_free(nclx);

    heif_content_light_level cll{};
    EXPECT_NE(heif_image_handle_get_content_light_level(handle, &cll), 0);
    EXPECT_GT(cll.max_content_light_level, 0);
    EXPECT_GT(cll.max_pic_average_light_level, 0);
    EXPECT_LE(cll.max_content_light_level, 10000);
    EXPECT_LE(cll.max_pic_average_light_level, 10000);

    heif_mastering_display_colour_volume mdcv{};
    EXPECT_NE(
        heif_image_handle_get_mastering_display_colour_volume(handle, &mdcv),
        0);
    EXPECT_EQ(mdcv.max_display_mastering_luminance, 10000000u);
    EXPECT_EQ(mdcv.min_display_mastering_luminance, 50u);
    EXPECT_EQ(mdcv.display_primaries_x[0], 8500);
    EXPECT_EQ(mdcv.display_primaries_y[0], 39850);
    EXPECT_EQ(mdcv.white_point_x, 15635);
    EXPECT_EQ(mdcv.white_point_y, 16450);

    heif_image_handle_release(handle);
    heif_context_free(ctx);
#endif
}

TEST_F(Sdr2HdrAvifTest, RejectsInvalidWriterArguments)
{
    if (!HeifHdrWriteSupported()) {
        SkipTest(std::string("HDR AVIF unavailable: ") + HeifHdrLastError());
        return;
    }

    std::vector<unsigned char> pixels(6, 0);
    EXPECT_EQ(HeifWriteHdrAvif(nullptr, 1, 1, pixels.data(), nullptr),
              IMAGE_ERROR_NULL_POINTER);
    EXPECT_EQ(HeifWriteHdrAvif("bad.heic", 1, 1, pixels.data(), nullptr),
              IMAGE_ERROR_INVALID_FORMAT);
    EXPECT_EQ(HeifWriteHdrAvif(filename_.c_str(), 0, 1, pixels.data(), nullptr),
              IMAGE_ERROR_INVALID_SIZE);
    EXPECT_EQ(HeifWriteHdrAvif(filename_.c_str(), 1, 1, nullptr, nullptr),
              IMAGE_ERROR_NULL_POINTER);

    HeifHdrWriteOptions options{};
    options.struct_size = static_cast<int>(sizeof(HeifHdrWriteOptions));
    options.quality = 101;
    options.speed = 6;
    options.full_chroma = 1;
    options.peak_nits = 1000.0;
    options.min_nits = 0.005;
    EXPECT_EQ(HeifWriteHdrAvif(filename_.c_str(), 2, 2,
                               pixels.data(), &options),
              IMAGE_ERROR_INVALID_FORMAT);
}
