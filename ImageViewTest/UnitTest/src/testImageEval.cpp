#include "test.h"
#include "imageeval.h"

#include <cmath>
#include <cstdint>
#include <vector>

using namespace ImageUtils;

// ============================================================================
// Unit tests for the image evaluation metrics in ImageViewLib/utils:
//   - ImageUtils::CalcImageHistogram  per-channel 256-bin histogram
//   - ImageUtils::CalcPSNR            byte-wise PSNR with MSE=255 peak
// ============================================================================

namespace
{

// 4x2 RGB pattern with repeats (chosen so per-bin counts are > 1).
std::vector<unsigned char> MakeRgb4x2()
{
    const unsigned char px[8][3] = {
        { 10, 10, 10 }, { 10, 20, 30 },
        { 20, 20, 30 }, { 30, 30, 30 },
        { 255, 0, 128 }, { 10, 20, 30 },
        { 20, 20, 30 }, { 30, 30, 30 },
    };
    std::vector<unsigned char> v;
    v.reserve(8 * 3);
    for (const auto& p : px)
        v.insert(v.end(), p, p + 3);
    return v;
}

std::vector<unsigned char> MakePattern(size_t len, unsigned seed)
{
    std::vector<unsigned char> v(len);
    for (size_t i = 0; i < len; ++i)
        v[i] = (unsigned char)((i * 131 + seed * 7) & 0xFF);
    return v;
}

} // namespace

// ----------------------------------------------------------------------------
// CalcImageHistogram
// ----------------------------------------------------------------------------

TEST(ImageHistogram, KnownPatternRGB)
{
    std::vector<unsigned char> img = MakeRgb4x2();

    ImageHistogram h;
    ASSERT_EQ(0, CalcImageHistogram(img.data(), 4, 2, 3, &h));

    EXPECT_EQ(3, h.channels);
    EXPECT_EQ(6u, h.maxCount);

    // Channel 0: 10x3, 20x2, 30x2, 255x1
    EXPECT_EQ(3u, h.bins[0][10]);
    EXPECT_EQ(2u, h.bins[0][20]);
    EXPECT_EQ(2u, h.bins[0][30]);
    EXPECT_EQ(1u, h.bins[0][255]);
    EXPECT_EQ(0u, h.bins[0][0]);

    // Channel 1: 0x1, 10x1, 20x4, 30x2
    EXPECT_EQ(1u, h.bins[1][0]);
    EXPECT_EQ(1u, h.bins[1][10]);
    EXPECT_EQ(4u, h.bins[1][20]);
    EXPECT_EQ(2u, h.bins[1][30]);

    // Channel 2: 10x1, 30x6, 128x1
    EXPECT_EQ(1u, h.bins[2][10]);
    EXPECT_EQ(6u, h.bins[2][30]);
    EXPECT_EQ(1u, h.bins[2][128]);

    // Counts must sum to the pixel count for every channel.
    for (int c = 0; c < h.channels; ++c)
    {
        uint64_t sum = 0;
        for (int v = 0; v < ImageHistogram::kBins; ++v)
            sum += h.bins[c][v];
        EXPECT_EQ(8u, sum) << "channel " << c;
    }
}

TEST(ImageHistogram, GrayConstant)
{
    std::vector<unsigned char> img(15, 42);   // 5x3, 1 channel

    ImageHistogram h;
    ASSERT_EQ(0, CalcImageHistogram(img.data(), 5, 3, 1, &h));

    EXPECT_EQ(1, h.channels);
    EXPECT_EQ(15u, h.bins[0][42]);
    EXPECT_EQ(15u, h.maxCount);
    EXPECT_EQ(0u, h.bins[0][0]);
    EXPECT_EQ(0u, h.bins[0][255]);
}

TEST(ImageHistogram, RgbaAlphaCounted)
{
    // 1x2 RGBA; alpha is histogrammed like any other channel.
    const unsigned char px[2][4] = {
        { 1, 2, 3, 255 }, { 4, 5, 6, 128 },
    };
    std::vector<unsigned char> img;
    img.insert(img.end(), px[0], px[0] + 4);
    img.insert(img.end(), px[1], px[1] + 4);

    ImageHistogram h;
    ASSERT_EQ(0, CalcImageHistogram(img.data(), 1, 2, 4, &h));

    EXPECT_EQ(4, h.channels);
    EXPECT_EQ(1u, h.bins[3][255]);
    EXPECT_EQ(1u, h.bins[3][128]);
    EXPECT_EQ(1u, h.bins[0][1]);
    EXPECT_EQ(1u, h.bins[2][6]);
}

TEST(ImageHistogram, ResetSemantics)
{
    std::vector<unsigned char> img(1, 7);     // 1x1 gray

    // Pollute the destination, then verify full internal reset.
    ImageHistogram h;
    h.channels = 3;
    h.maxCount = 999u;
    h.bins[0][5] = 777u;
    h.bins[2][255] = 555u;

    ASSERT_EQ(0, CalcImageHistogram(img.data(), 1, 1, 1, &h));
    EXPECT_EQ(1, h.channels);
    EXPECT_EQ(1u, h.maxCount);
    EXPECT_EQ(0u, h.bins[0][5]);
    EXPECT_EQ(0u, h.bins[2][255]);
    EXPECT_EQ(1u, h.bins[0][7]);

    // Direct reset() also clears everything.
    h.reset();
    EXPECT_EQ(0, h.channels);
    EXPECT_EQ(0u, h.maxCount);
    EXPECT_EQ(0u, h.bins[0][7]);
}

TEST(ImageHistogram, InvalidArgs)
{
    std::vector<unsigned char> img(4, 0);
    ImageHistogram h;

    EXPECT_EQ(-1, CalcImageHistogram(nullptr, 2, 2, 1, &h));   // null data
    EXPECT_EQ(-1, CalcImageHistogram(img.data(), 2, 2, 1, nullptr)); // null out
    EXPECT_EQ(-1, CalcImageHistogram(img.data(), 0, 2, 1, &h)); // width 0
    EXPECT_EQ(-1, CalcImageHistogram(img.data(), 2, -1, 1, &h)); // height < 0
    EXPECT_EQ(-1, CalcImageHistogram(img.data(), 2, 2, 0, &h)); // channels 0
    EXPECT_EQ(-1, CalcImageHistogram(img.data(), 2, 2, 5, &h)); // channels > 4
}

// ----------------------------------------------------------------------------
// CalcPSNR
// ----------------------------------------------------------------------------

TEST(PSNR, IdenticalIsInfinite)
{
    std::vector<unsigned char> a = MakePattern(1000, 3);
    std::vector<unsigned char> b = a;

    double mse = 1.0;
    const double psnr = CalcPSNR(a.data(), b.data(), a.size(), &mse);
    EXPECT_TRUE(std::isinf(psnr)) << psnr;
    EXPECT_GT(psnr, 0.0);                     // +inf, not -inf
    EXPECT_DOUBLE_EQ(0.0, mse);
}

TEST(PSNR, KnownDelta)
{
    // 8 bytes, single diff of +5: MSE = 25/8.
    std::vector<unsigned char> a = { 10, 20, 30, 40, 50, 60, 70, 80 };
    std::vector<unsigned char> b = a;
    b[0] = (unsigned char)(a[0] + 5);

    double mse = 0.0;
    const double psnr = CalcPSNR(a.data(), b.data(), a.size(), &mse);
    EXPECT_DOUBLE_EQ(25.0 / 8.0, mse);
    EXPECT_DOUBLE_EQ(10.0 * std::log10(255.0 * 255.0 / (25.0 / 8.0)), psnr);

    // Two diffs (+5, +3) over 8 bytes: MSE = 34/8.
    b[7] = (unsigned char)(a[7] + 3);
    const double psnr2 = CalcPSNR(a.data(), b.data(), a.size(), &mse);
    EXPECT_DOUBLE_EQ(34.0 / 8.0, mse);
    EXPECT_DOUBLE_EQ(10.0 * std::log10(255.0 * 255.0 / (34.0 / 8.0)), psnr2);
}

TEST(PSNR, MaxContrastIsZeroDB)
{
    // All 0x00 vs all 0xFF: MSE = 255^2 → PSNR = 0 dB.
    std::vector<unsigned char> a(64, 0x00);
    std::vector<unsigned char> b(64, 0xFF);

    double mse = 0.0;
    const double psnr = CalcPSNR(a.data(), b.data(), a.size(), &mse);
    EXPECT_DOUBLE_EQ(255.0 * 255.0, mse);
    EXPECT_DOUBLE_EQ(0.0, psnr);
}

TEST(PSNR, Symmetric)
{
    std::vector<unsigned char> a = MakePattern(4096, 11);
    std::vector<unsigned char> b = a;
    b[100] ^= 0x0F;
    b[2000] ^= 0xF0;

    EXPECT_DOUBLE_EQ(CalcPSNR(a.data(), b.data(), a.size()),
                     CalcPSNR(b.data(), a.data(), a.size()));
}

TEST(PSNR, InvalidArgs)
{
    std::vector<unsigned char> a = MakePattern(16, 5);

    double mse = 0.0;
    EXPECT_EQ(-1.0, CalcPSNR(nullptr, a.data(), a.size(), &mse));
    EXPECT_DOUBLE_EQ(-1.0, mse);
    EXPECT_EQ(-1.0, CalcPSNR(a.data(), nullptr, a.size(), &mse));
    EXPECT_EQ(-1.0, CalcPSNR(a.data(), a.data(), 0, &mse));
    EXPECT_DOUBLE_EQ(-1.0, mse);
}
