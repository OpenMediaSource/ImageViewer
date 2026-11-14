#include "test.h"
#include "imagehdr.h"
#include "imageio.h"
#include "imagedefines.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace
{

ImageHdr::ToneMapOptions ToneMapOptions()
{
    ImageHdr::ToneMapOptions options = ImageHdr::MakeDefaultToneMapOptions();
    options.structSize = static_cast<int>(sizeof(ImageHdr::ToneMapOptions));
    options.enabled = 1;
    options.operatorType = ImageHdr::TONEMAP_BT2390;
    options.targetNits = 100.0f;
    options.sourcePeakNits = 0.0f;
    options.exposure = 0.0f;
    return options;
}

uint16_t ToSample(float pqCode)
{
    const float clamped = std::max(0.0f, std::min(1.0f, pqCode));
    return static_cast<uint16_t>(clamped * 1023.0f + 0.5f);
}

void WriteRadianceFile(const char* filename)
{
    static const char header[] =
        "#?RADIANCE\n"
        "FORMAT=32-bit_rle_rgbe\n"
        "\n"
        "-Y 1 +X 2\n";
    // Flat RGBE pixels (width < 8 disables stb's scanline RLE).
    static const unsigned char pixels[8] = {
        0, 0, 0, 0,          // black
        127, 127, 127, 129,  // ~1.0 linear (diffuse white)
    };

    std::ofstream file(filename, std::ios::binary | std::ios::trunc);
    file.write(header, static_cast<std::streamsize>(sizeof(header) - 1));
    file.write(reinterpret_cast<const char*>(pixels), 8);
}

} // namespace

TEST(Hdr2SdrToneMapTest, PqTransferMatchesReferencePoints)
{
    EXPECT_NEAR(ImageHdr::PqToNits(0.0f), 0.0f, 1e-4f);
    EXPECT_NEAR(ImageHdr::NitsToPq(0.0f), 0.0f, 1e-6f);
    EXPECT_NEAR(ImageHdr::NitsToPq(100.0f), 0.508078f, 1e-4f);
    EXPECT_NEAR(ImageHdr::NitsToPq(1000.0f), 0.751827f, 1e-4f);
    EXPECT_NEAR(ImageHdr::NitsToPq(10000.0f), 1.0f, 1e-5f);
    EXPECT_NEAR(ImageHdr::PqToNits(ImageHdr::NitsToPq(203.0f)), 203.0f, 0.05f);
    EXPECT_NEAR(ImageHdr::PqToNits(ImageHdr::NitsToPq(4000.0f)), 4000.0f, 1.0f);

    float previous = -1.0f;
    for (int i = 0; i <= 100; ++i)
    {
        const float nits = ImageHdr::PqToNits(static_cast<float>(i) / 100.0f);
        EXPECT_GE(nits, previous);
        previous = nits;
    }
}

TEST(Hdr2SdrToneMapTest, HlgReferenceWhiteAndSrgbEncoding)
{
    // BT.2100 HLG: 75% signal on a 1000-nit display is ~203 nits.
    EXPECT_NEAR(ImageHdr::HlgToNits(0.75f, 1000.0f), 203.0f, 1.5f);
    EXPECT_NEAR(ImageHdr::HlgToNits(0.0f, 1000.0f), 0.0f, 1e-6f);
    EXPECT_NEAR(ImageHdr::HlgToNits(1.0f, 1000.0f), 1000.0f, 0.5f);

    EXPECT_EQ(ImageHdr::LinearToSrgb8(0.0f), 0);
    EXPECT_EQ(ImageHdr::LinearToSrgb8(1.0f), 255);
    EXPECT_NEAR(ImageHdr::LinearToSrgb8(0.5f), 188, 1);
    EXPECT_EQ(ImageHdr::LinearToSrgb8(-1.0f), 0);
    EXPECT_EQ(ImageHdr::LinearToSrgb8(2.0f), 255);
}

TEST(Hdr2SdrToneMapTest, Bt2020ToBt709KeepsNeutralAxis)
{
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    ImageHdr::Bt2020ToBt709(r, g, b);
    EXPECT_NEAR(r, 1.0f, 1e-3f);
    EXPECT_NEAR(g, 1.0f, 1e-3f);
    EXPECT_NEAR(b, 1.0f, 1e-3f);

    r = 1.0f;
    g = 0.0f;
    b = 0.0f;
    ImageHdr::Bt2020ToBt709(r, g, b);
    EXPECT_GT(r, 1.5f);
    EXPECT_LT(g, 0.0f);
}

TEST(Hdr2SdrToneMapTest, Bt2390MapsPeakToTargetAndPreservesBlack)
{
    ImageHdr::ToneMapOptions options = ToneMapOptions();
    options.sourcePeakNits = 1000.0f;

    const uint16_t src[6] = {
        0, 0, 0,
        ToSample(ImageHdr::NitsToPq(1000.0f)),
        ToSample(ImageHdr::NitsToPq(1000.0f)),
        ToSample(ImageHdr::NitsToPq(1000.0f)),
    };
    unsigned char dst[6] = {};
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 2, 1, 3, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, options, dst, 3),
              IMAGE_ERROR_OK);

    EXPECT_LE(dst[0], 1);
    EXPECT_LE(dst[1], 1);
    EXPECT_LE(dst[2], 1);
    EXPECT_GE(dst[3], 250);
    EXPECT_GE(dst[4], 250);
    EXPECT_GE(dst[5], 250);
}

TEST(Hdr2SdrToneMapTest, Bt2390IsMonotonicAndCompressesMidtonesLess)
{
    ImageHdr::ToneMapOptions options = ToneMapOptions();
    options.sourcePeakNits = 1000.0f;

    const int count = 32;
    std::vector<uint16_t> src(static_cast<size_t>(count) * 3);
    for (int i = 0; i < count; ++i)
    {
        const float nits = 1000.0f * static_cast<float>(i) / (count - 1);
        const uint16_t sample = ToSample(ImageHdr::NitsToPq(nits));
        src[static_cast<size_t>(i) * 3 + 0] = sample;
        src[static_cast<size_t>(i) * 3 + 1] = sample;
        src[static_cast<size_t>(i) * 3 + 2] = sample;
    }

    std::vector<unsigned char> dst(static_cast<size_t>(count) * 3);
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src.data(), count, 1, 3, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, options, dst.data(), 3),
              IMAGE_ERROR_OK);

    for (int i = 1; i < count; ++i)
    {
        EXPECT_GE(static_cast<int>(dst[static_cast<size_t>(i) * 3]),
                  static_cast<int>(dst[static_cast<size_t>(i - 1) * 3]) - 1);
    }
    // A ~97-nit sample (roughly the SDR white point) must stay bright.
    const int index = count / 10;
    EXPECT_GE(dst[static_cast<size_t>(index) * 3], 200);

    options.operatorType = ImageHdr::TONEMAP_REINHARD;
    std::vector<unsigned char> reinhard(dst.size());
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src.data(), count, 1, 3, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, options, reinhard.data(), 3),
              IMAGE_ERROR_OK);
    for (int i = 1; i < count; ++i)
    {
        EXPECT_GE(static_cast<int>(reinhard[static_cast<size_t>(i) * 3]),
                  static_cast<int>(reinhard[static_cast<size_t>(i - 1) * 3]) - 1);
    }
}

TEST(Hdr2SdrToneMapTest, AutoPeakMatchesExplicitPeak)
{
    ImageHdr::ToneMapOptions autoOptions = ToneMapOptions();
    ImageHdr::ToneMapOptions explicitOptions = ToneMapOptions();
    explicitOptions.sourcePeakNits = 1000.0f;

    const uint16_t src[6] = {
        ToSample(ImageHdr::NitsToPq(100.0f)),
        ToSample(ImageHdr::NitsToPq(100.0f)),
        ToSample(ImageHdr::NitsToPq(100.0f)),
        ToSample(ImageHdr::NitsToPq(1000.0f)),
        ToSample(ImageHdr::NitsToPq(1000.0f)),
        ToSample(ImageHdr::NitsToPq(1000.0f)),
    };
    unsigned char autoDst[6] = {};
    unsigned char explicitDst[6] = {};
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 2, 1, 3, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, autoOptions, autoDst, 3),
              IMAGE_ERROR_OK);
    ASSERT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 2, 1, 3, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, explicitOptions, explicitDst, 3),
              IMAGE_ERROR_OK);

    for (int i = 0; i < 6; ++i)
        EXPECT_LE(std::abs(static_cast<int>(autoDst[i]) -
                           static_cast<int>(explicitDst[i])), 2);
}

TEST(Hdr2SdrToneMapTest, RadianceToneMapPreservesMidtonesAndRollsOffHighlights)
{
    const float src[6] = {
        0.0f, 0.0f, 0.0f,
        10.0f, 10.0f, 10.0f,
    };
    unsigned char dst[6] = {};
    ASSERT_EQ(ImageHdr::ToneMapRadiance2Sdr(
                  src, 2, 1, 3, ToneMapOptions(), dst, 3),
              IMAGE_ERROR_OK);

    EXPECT_LE(dst[0], 1);
    EXPECT_GE(dst[3], 250);
    EXPECT_GE(dst[4], 250);
    EXPECT_GE(dst[5], 250);

    // A 0.18 linear midtone must not be crushed or blown out.
    const float mid[3] = { 0.18f, 0.18f, 0.18f };
    unsigned char midDst[3] = {};
    ImageHdr::ToneMapOptions options = ToneMapOptions();
    options.sourcePeakNits = 100.0f;
    ASSERT_EQ(ImageHdr::ToneMapRadiance2Sdr(
                  mid, 1, 1, 3, options, midDst, 3),
              IMAGE_ERROR_OK);
    EXPECT_GE(midDst[0], 110);
    EXPECT_LE(midDst[0], 126);
}

TEST(Hdr2SdrToneMapTest, RejectsInvalidArguments)
{
    ImageHdr::ToneMapOptions options = ToneMapOptions();
    const uint16_t src[3] = { 0, 0, 0 };
    unsigned char dst[3] = {};

    EXPECT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  nullptr, 1, 1, 3, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, options, dst, 3),
              IMAGE_ERROR_NULL_POINTER);
    EXPECT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 0, 1, 3, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, options, dst, 3),
              IMAGE_ERROR_INVALID_SIZE);
    EXPECT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 1, 1, 2, 0, 10, false,
                  ImageHdr::TRANSFER_PQ, options, dst, 3),
              IMAGE_ERROR_INVALID_FORMAT);
    EXPECT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 1, 1, 3, 0, 8, false,
                  ImageHdr::TRANSFER_PQ, options, dst, 3),
              IMAGE_ERROR_INVALID_FORMAT);
    EXPECT_EQ(ImageHdr::ToneMapHdr2Sdr(
                  src, 1, 1, 3, 0, 10, false,
                  ImageHdr::TRANSFER_SRGB, options, dst, 3),
              IMAGE_ERROR_UNSUPPORTED_CONVERSION);

    options.enabled = 2;
    EXPECT_NE(ImageHdr::ValidateToneMapOptions(options, nullptr), IMAGE_ERROR_OK);

    options = ToneMapOptions();
    options.structSize = 12345;
    EXPECT_NE(ImageHdr::ValidateToneMapOptions(options, nullptr), IMAGE_ERROR_OK);

    options = ToneMapOptions();
    options.targetNits = 0.0f;
    EXPECT_NE(ImageHdr::ValidateToneMapOptions(options, nullptr), IMAGE_ERROR_OK);

    options = ToneMapOptions();
    options.operatorType = 42;
    EXPECT_NE(ImageHdr::ValidateToneMapOptions(options, nullptr), IMAGE_ERROR_OK);

    EXPECT_EQ(ImageHdr::ResolveToneMapOptions().enabled, 1);
}

TEST(Hdr2SdrToneMapTest, DecodesRadianceThroughReader)
{
    const char* filename = "ImageViewTest_radiance.hdr";
    std::remove(filename);
    WriteRadianceFile(filename);

    ImageIO::ImageReader reader;
    ASSERT_TRUE(reader.Load(filename));
    EXPECT_EQ(reader.getWidth(), 2);
    EXPECT_EQ(reader.getHeight(), 1);

    Image::ImageBuffer decoded;
    ASSERT_EQ(reader.ReadFrame(0, decoded), IMAGE_ERROR_OK);
    ASSERT_TRUE(decoded.Valid());
    EXPECT_EQ(decoded.width, 2);
    EXPECT_EQ(decoded.height, 1);
    EXPECT_EQ(decoded.channels, 3);

    EXPECT_LE(decoded.data[0], 1);
    EXPECT_LE(decoded.data[1], 1);
    EXPECT_LE(decoded.data[2], 1);
    EXPECT_GE(decoded.data[3], 245);
    EXPECT_GE(decoded.data[4], 245);
    EXPECT_GE(decoded.data[5], 245);

    std::remove(filename);
}

TEST(Hdr2SdrToneMapTest, DirectRadianceReadMatchesReader)
{
    const char* filename = "ImageViewTest_radiance_direct.hdr";
    std::remove(filename);
    WriteRadianceFile(filename);

    Image::ImageBuffer decoded;
    ASSERT_EQ(Hdr2SdrRead(filename, decoded), IMAGE_ERROR_OK);
    ASSERT_TRUE(decoded.Valid());
    EXPECT_EQ(decoded.channels, 3);
    EXPECT_GE(decoded.data[3], 245);

    EXPECT_EQ(Hdr2SdrRead(nullptr, decoded), IMAGE_ERROR_NULL_POINTER);
    EXPECT_EQ(Hdr2SdrRead("does_not_exist.hdr", decoded),
              IMAGE_ERROR_FILE_READ_FAILED);

    std::remove(filename);
}
