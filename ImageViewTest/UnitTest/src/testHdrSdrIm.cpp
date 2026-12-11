#include "test.h"
#include "image.h"
#include "imagebuffer.h"
#include "imagecolorinfo.h"
#include "imagehdr.h"
#include "imagedefines.h"

#include <cstdint>
#include <cstring>

TEST(ImSdr2HdrTest, ConvertsBlackAndWhiteToPq10)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(2, 1, 4, 0, false, 8);
    ASSERT_TRUE(src.Valid());
    const uint8_t pixels[8] = { 0, 0, 0, 255, 255, 255, 255, 255 };
    std::memcpy(src.data, pixels, sizeof(pixels));

    Image::ImageBuffer dst;
    Image::ImageColorInfo color;
    ASSERT_EQ(Image::ImSdr2Hdr(src, dst, &color), IMAGE_ERROR_OK);

    ASSERT_TRUE(dst.Valid());
    EXPECT_EQ(dst.width, 2);
    EXPECT_EQ(dst.height, 1);
    EXPECT_EQ(dst.channels, 3);
    EXPECT_EQ(dst.bitDepth, 10);
    EXPECT_EQ(dst.size, static_cast<size_t>(2) * 6u);

    const uint16_t* out = dst.Data16();
    for (int c = 0; c < 3; ++c) {
        EXPECT_LE(out[c], 2);
        EXPECT_GE(out[3 + c], 500);
        EXPECT_LE(out[3 + c], 1023);
    }

    EXPECT_EQ(color.transferCode, 16);
    EXPECT_EQ(color.colorPrimaries, 9);
    EXPECT_TRUE(color.bt2020Primaries);
}

TEST(ImSdr2HdrTest, RejectsDisabledOptionsAndBadArgs)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(1, 1, 4, 0, false, 8);
    ASSERT_TRUE(src.Valid());
    Image::ImageBuffer dst;
    Image::ImageColorInfo color;

    EXPECT_EQ(Image::ImSdr2Hdr(src, dst, &color, ImageHdr::Sdr2HdrOptions{}),
              IMAGE_ERROR_INVALID_FORMAT);

    ImageHdr::Sdr2HdrOptions off = ImageHdr::MakeDefaultSdr2HdrOptions();
    off.enabled = 0;
    EXPECT_EQ(Image::ImSdr2Hdr(src, dst, &color, off),
              IMAGE_ERROR_INVALID_FORMAT);

    ImageHdr::Sdr2HdrOptions bad = ImageHdr::MakeDefaultSdr2HdrOptions();
    bad.highlightKnee = 1.0f;
    EXPECT_NE(ImageHdr::ValidateSdr2HdrOptions(bad, nullptr), IMAGE_ERROR_OK);

    Image::ImageBuffer empty;
    EXPECT_EQ(Image::ImSdr2Hdr(empty, dst, &color), IMAGE_ERROR_INVALID_FORMAT);
}

TEST(ImHdr2SdrTest, ToneMapsPqBlackAndWhite)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(2, 1, 4, 0, false, 10);
    ASSERT_TRUE(src.Valid());
    uint16_t* s = src.Data16();
    for (int c = 0; c < 4; ++c)
        s[c] = 0;
    for (int c = 0; c < 3; ++c)
        s[4 + c] = 1023;
    s[7] = 1023;

    Image::ImageColorInfo color;
    color.transferCode = 16;       // PQ
    color.bt2020Primaries = true;
    color.sourcePeakNits = 1000.0f;

    Image::ImageBuffer dst;
    ASSERT_EQ(Image::ImHdr2Sdr(src, color, dst), IMAGE_ERROR_OK);

    ASSERT_TRUE(dst.Valid());
    EXPECT_EQ(dst.channels, 4);
    EXPECT_EQ(dst.bitDepth, 8);
    EXPECT_LT(dst.data[0], 16);
    EXPECT_GT(dst.data[4], 200);
}

TEST(ImHdr2SdrTest, RejectsUnsupportedTransfer)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(1, 1, 4, 0, false, 10);
    ASSERT_TRUE(src.Valid());
    Image::ImageColorInfo color;    // transferCode == 0 -> unsupported
    Image::ImageBuffer dst;
    EXPECT_EQ(Image::ImHdr2Sdr(src, color, dst), IMAGE_ERROR_INVALID_FORMAT);
}
