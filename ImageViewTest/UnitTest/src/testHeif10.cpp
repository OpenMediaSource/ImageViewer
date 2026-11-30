#include "test.h"
#include "imageheif.h"
#include "image.h"
#include "imageformat.h"
#include "imagedefines.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// ============================================================================
// 10/12-bit HEIF/AVIF I/O tests.
//
// HeifWrite16() only emits AVIF (AV1), so these tests are skipped when no AV1
// encoder is available (see HeifWrite16Supported()).
// ============================================================================

namespace
{
    // NCLX constant values (libheif heif_color.h); kept numeric so the test
    // does not depend on libheif's bundled include layout.
    enum : int
    {
        kTransferBt709 = 1,
        kTransferPq = 16,
        kPrimariesBt709 = 1,
        kPrimariesBt2020 = 9,
        kMatrixBt709 = 1,
        kMatrixBt2020Ncl = 9
    };

    std::vector<uint16_t> MakeGradient(int width, int height, int channels,
                                       int bits)
    {
        const int maxValue = (1 << bits) - 1;
        std::vector<uint16_t> samples(
            static_cast<std::size_t>(width) * height * channels);

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                const std::size_t o =
                    (static_cast<std::size_t>(y) * width + x) * channels;
                samples[o + 0] = static_cast<uint16_t>(
                    (x * maxValue) / std::max(1, width - 1));
                samples[o + 1] = static_cast<uint16_t>(
                    (y * maxValue) / std::max(1, height - 1));
                samples[o + 2] = static_cast<uint16_t>(
                    ((x + y) * maxValue) / std::max(1, width + height - 2));
                if (channels == 4)
                    samples[o + 3] = static_cast<uint16_t>(maxValue);
            }
        }
        return samples;
    }

    double MeanAbsError(const std::vector<uint16_t>& a, int aChannels,
                        const std::vector<uint16_t>& b, int bChannels,
                        int compareChannels)
    {
        const std::size_t pixels = std::min(
            a.size() / static_cast<std::size_t>(aChannels),
            b.size() / static_cast<std::size_t>(bChannels));
        double sum = 0.0;
        std::size_t count = 0;
        for (std::size_t i = 0; i < pixels; ++i)
        {
            const std::size_t ia = i * static_cast<std::size_t>(aChannels);
            const std::size_t ib = i * static_cast<std::size_t>(bChannels);
            for (int c = 0; c < compareChannels; ++c)
            {
                sum += std::fabs(static_cast<double>(a[ia + c]) -
                                 static_cast<double>(b[ib + c]));
                ++count;
            }
        }
        return count > 0 ? sum / static_cast<double>(count) : 0.0;
    }
} // namespace

class Heif10Test : public TestBase
{
protected:
    void TearDown() override
    {
        for (const std::string& path : tempFiles_)
            std::remove(path.c_str());
        tempFiles_.clear();
    }

    std::string TempPath(const char* name)
    {
        const std::string path = std::string("test_heif10_") + name;
        tempFiles_.push_back(path);
        return path;
    }

    std::vector<std::string> tempFiles_;
};

TEST_F(Heif10Test, WriteReadSdr10BitRgb)
{
    if (!HeifWrite16Supported())
    {
        SkipTest(std::string("AVIF encoder unavailable: ") + HeifWrite16LastError());
        return;
    }

    const int width = 8;
    const int height = 8;
    const int channels = 3;
    const int bits = 10;
    const std::vector<uint16_t> src = MakeGradient(width, height, channels, bits);
    const std::string path = TempPath("sdr10.avif");

    HeifWrite16Options options{};
    options.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
    options.quality = 90;
    options.speed = 6;
    options.full_chroma = 1;
    options.bit_depth = bits;
    options.channels = channels;
    options.transfer = kTransferBt709;
    options.color_primaries = kPrimariesBt709;
    options.matrix_coefficients = kMatrixBt709;
    options.full_range = 1;

    ASSERT_EQ(HeifWrite16(path.c_str(), width, height, src.data(), &options),
              IMAGE_ERROR_OK) << HeifWrite16LastError();

    HeifImage16 decoded;
    ASSERT_EQ(HeifRead16(path.c_str(), decoded, 3), IMAGE_ERROR_OK);
    EXPECT_EQ(decoded.width, width);
    EXPECT_EQ(decoded.height, height);
    EXPECT_EQ(decoded.bitsPerChannel, bits);
    EXPECT_TRUE(decoded.channels == 3 || decoded.channels == 4);
    ASSERT_EQ(decoded.samples.size(),
              static_cast<std::size_t>(width) * height * decoded.channels);
    EXPECT_EQ(decoded.transferCode, kTransferBt709);
    EXPECT_EQ(decoded.colorPrimaries, kPrimariesBt709);

    // Lossy codec: compare RGB channels only, with a generous tolerance.
    const double mae = MeanAbsError(src, channels, decoded.samples,
                                    decoded.channels, /*compare*/ 3);
    EXPECT_LT(mae, 48.0);
}

TEST_F(Heif10Test, ProbesAvif10AsHighBitDepthFormat)
{
    if (!HeifWrite16Supported())
    {
        SkipTest(std::string("AVIF encoder unavailable: ") + HeifWrite16LastError());
        return;
    }

    const int width = 8;
    const int height = 8;
    const std::vector<uint16_t> src = MakeGradient(width, height, 3, 10);
    const std::string path = TempPath("probe10.avif");

    HeifWrite16Options options{};
    options.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
    options.bit_depth = 10;
    options.channels = 3;
    options.transfer = kTransferBt709;
    options.color_primaries = kPrimariesBt709;
    options.matrix_coefficients = kMatrixBt709;
    options.full_range = 1;
    ASSERT_EQ(HeifWrite16(path.c_str(), width, height, src.data(), &options),
              IMAGE_ERROR_OK) << HeifWrite16LastError();

    int w = 0, h = 0, ch = 0, fmt = 0;
    unsigned long size = 0;
    ASSERT_EQ(Image::ImProbe(path, w, h, ch, fmt, size), 0);
    EXPECT_EQ(fmt, Format::IMAGE_FORMAT_AVIF_10);
}

TEST_F(Heif10Test, ImWriteAvif10FromRgb8)
{
    if (!HeifWrite16Supported())
    {
        SkipTest(std::string("AVIF encoder unavailable: ") + HeifWrite16LastError());
        return;
    }

    const int width = 8;
    const int height = 8;
    Image::Mat rgb(width, height, 3, Image::CV_8U);
    for (int r = 0; r < height; ++r)
    {
        for (int c = 0; c < width; ++c)
        {
            rgb.At<unsigned char>(r, c, 0) = static_cast<unsigned char>(c * 31);
            rgb.At<unsigned char>(r, c, 1) = static_cast<unsigned char>(r * 31);
            rgb.At<unsigned char>(r, c, 2) =
                static_cast<unsigned char>((r + c) * 15);
        }
    }

    const std::string path = TempPath("imwrite10.avif");
    ASSERT_EQ(Image::ImWrite(path, rgb, Format::IMAGE_FORMAT_AVIF_10),
              IMAGE_ERROR_OK);

    HeifImage16 decoded;
    ASSERT_EQ(HeifRead16(path.c_str(), decoded, 4), IMAGE_ERROR_OK);
    EXPECT_EQ(decoded.bitsPerChannel, 10);
    EXPECT_EQ(decoded.width, width);
    EXPECT_EQ(decoded.height, height);

    // 10/12-bit HEIF (HEVC) has no bundled encoder.
    const std::string heifPath = TempPath("imwrite10.heif");
    EXPECT_EQ(Image::ImWrite(heifPath, rgb, Format::IMAGE_FORMAT_HEIF_10),
              IMAGE_ERROR_FORMAT_NOT_SUPPORTED);
}

TEST_F(Heif10Test, WriteRead12BitRgb)
{
    if (!HeifWrite16Supported())
    {
        SkipTest(std::string("AVIF encoder unavailable: ") + HeifWrite16LastError());
        return;
    }

    const int width = 8;
    const int height = 8;
    const int channels = 3;
    const int bits = 12;
    const std::vector<uint16_t> src = MakeGradient(width, height, channels, bits);
    const std::string path = TempPath("sdr12.avif");

    HeifWrite16Options options{};
    options.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
    options.quality = 90;
    options.speed = 6;
    options.full_chroma = 1;
    options.bit_depth = bits;
    options.channels = channels;
    options.transfer = kTransferBt709;
    options.color_primaries = kPrimariesBt709;
    options.matrix_coefficients = kMatrixBt709;
    options.full_range = 1;

    const int rc = HeifWrite16(path.c_str(), width, height, src.data(), &options);
    if (rc != IMAGE_ERROR_OK)
    {
        SkipTest(std::string("12-bit AVIF encode unsupported: ") +
                 HeifWrite16LastError());
        return;
    }

    HeifImage16 decoded;
    ASSERT_EQ(HeifRead16(path.c_str(), decoded, 3), IMAGE_ERROR_OK);
    EXPECT_EQ(decoded.bitsPerChannel, bits);
    EXPECT_EQ(decoded.width, width);
    EXPECT_EQ(decoded.height, height);
}

TEST_F(Heif10Test, WriteReadHdr10BitPq)
{
    if (!HeifWrite16Supported())
    {
        SkipTest(std::string("AVIF encoder unavailable: ") + HeifWrite16LastError());
        return;
    }

    const int width = 8;
    const int height = 8;
    const int channels = 3;
    const int bits = 10;
    const std::vector<uint16_t> src = MakeGradient(width, height, channels, bits);
    const std::string path = TempPath("hdr10.avif");

    HeifWrite16Options options{};
    options.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
    options.quality = 90;
    options.speed = 6;
    options.full_chroma = 1;
    options.bit_depth = bits;
    options.channels = channels;
    options.transfer = kTransferPq;
    options.color_primaries = kPrimariesBt2020;
    options.matrix_coefficients = kMatrixBt2020Ncl;
    options.full_range = 1;
    options.peak_nits = 1000.0f;
    options.min_nits = 0.005f;

    ASSERT_EQ(HeifWrite16(path.c_str(), width, height, src.data(), &options),
              IMAGE_ERROR_OK) << HeifWrite16LastError();

    HeifImage16 decoded;
    ASSERT_EQ(HeifRead16(path.c_str(), decoded, 3), IMAGE_ERROR_OK);
    EXPECT_EQ(decoded.bitsPerChannel, bits);
    EXPECT_EQ(decoded.transferCode, kTransferPq);
    EXPECT_EQ(decoded.colorPrimaries, kPrimariesBt2020);
    EXPECT_TRUE(decoded.bt2020Primaries);
    EXPECT_GT(decoded.sourcePeakNits, 0.0f);
}

TEST_F(Heif10Test, WriteRead10BitRgba)
{
    if (!HeifWrite16Supported())
    {
        SkipTest(std::string("AVIF encoder unavailable: ") + HeifWrite16LastError());
        return;
    }

    const int width = 8;
    const int height = 8;
    const int channels = 4;
    const int bits = 10;
    const std::vector<uint16_t> src = MakeGradient(width, height, channels, bits);
    const std::string path = TempPath("rgba10.avif");

    HeifWrite16Options options{};
    options.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
    options.quality = 90;
    options.speed = 6;
    options.full_chroma = 1;
    options.bit_depth = bits;
    options.channels = channels;
    options.transfer = kTransferBt709;
    options.color_primaries = kPrimariesBt709;
    options.matrix_coefficients = kMatrixBt709;
    options.full_range = 1;

    ASSERT_EQ(HeifWrite16(path.c_str(), width, height, src.data(), &options),
              IMAGE_ERROR_OK) << HeifWrite16LastError();

    HeifImage16 decoded;
    ASSERT_EQ(HeifRead16(path.c_str(), decoded, 4), IMAGE_ERROR_OK);
    EXPECT_EQ(decoded.channels, 4);
    EXPECT_EQ(decoded.bitsPerChannel, bits);
    // Alpha is opaque in the source; codecs may quantize it, so only check RGB.
    const double mae = MeanAbsError(src, channels, decoded.samples,
                                    decoded.channels, 3);
    EXPECT_LT(mae, 48.0);
}

#ifdef HAS_LIBHEIF
TEST_F(Heif10Test, RejectsInvalidWriteArguments)
{
    const std::vector<uint16_t> pixels(3 * 4 * 4, 0);
    const std::string avif = TempPath("invalid.avif");
    const std::string heic = TempPath("invalid.heic");

    EXPECT_EQ(HeifWrite16(nullptr, 2, 2, pixels.data(), nullptr),
              IMAGE_ERROR_NULL_POINTER);
    EXPECT_EQ(HeifWrite16(avif.c_str(), 2, 2, nullptr, nullptr),
              IMAGE_ERROR_NULL_POINTER);
    EXPECT_EQ(HeifWrite16(avif.c_str(), 0, 2, pixels.data(), nullptr),
              IMAGE_ERROR_INVALID_SIZE);
    EXPECT_EQ(HeifWrite16(heic.c_str(), 2, 2, pixels.data(), nullptr),
              IMAGE_ERROR_INVALID_FORMAT);

    HeifWrite16Options options{};
    options.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
    options.bit_depth = 9;
    options.channels = 3;
    EXPECT_EQ(HeifWrite16(avif.c_str(), 2, 2, pixels.data(), &options),
              IMAGE_ERROR_INVALID_FORMAT);

    options.bit_depth = 10;
    options.channels = 5;
    EXPECT_EQ(HeifWrite16(avif.c_str(), 2, 2, pixels.data(), &options),
              IMAGE_ERROR_INVALID_FORMAT);
}
#endif
