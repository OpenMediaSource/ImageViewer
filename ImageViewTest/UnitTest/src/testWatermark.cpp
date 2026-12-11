#include "test.h"
#include "image.h"
#include "imagebuffer.h"
#include "imagedefines.h"
#include "imageformat.h"
#include "imageprocess.h"

#include <cstring>
#include <vector>

namespace
{
    ImageProcess::WatermarkOptions MakeOptions(const char* text)
    {
        ImageProcess::WatermarkOptions options;
        options.text = text;
        options.fontPixelHeight = 64;
        options.color[0] = 1.0f;
        options.color[1] = 1.0f;
        options.color[2] = 1.0f;
        options.opacity = 1.0f;
        options.centerX = 0.5f;
        options.centerY = 0.5f;
        options.height = 0.5f;
        options.rotationDegrees = 0.0f;
        options.tile = false;
        options.tileSpacing = 0.25f;
        return options;
    }

    int RegionSum(const Image::ImageBuffer& buffer, int x0, int y0,
        int x1, int y1)
    {
        int sum = 0;
        for (int y = y0; y < y1; ++y)
        {
            const unsigned char* row = buffer.Row(y);
            for (int x = x0; x < x1; ++x)
            {
                for (int c = 0; c < 3; ++c)
                {
                    sum += row[static_cast<size_t>(x) *
                        static_cast<size_t>(buffer.channels) +
                        static_cast<size_t>(c)];
                }
            }
        }
        return sum;
    }

    Image::ImageBuffer CloneTight(const Image::ImageBuffer& source)
    {
        Image::ImageBuffer clone = Image::ImageBuffer::Alloc(
            source.width, source.height, source.channels);
        if (!clone.Valid())
            return clone;
        const size_t rowBytes = source.RowBytes();
        for (int y = 0; y < source.height; ++y)
            std::memcpy(clone.Row(y), source.Row(y), rowBytes);
        return clone;
    }

    bool SameRows(const Image::ImageBuffer& a, const Image::ImageBuffer& b)
    {
        if (a.width != b.width || a.height != b.height ||
            a.channels != b.channels)
        {
            return false;
        }
        const size_t rowBytes = a.RowBytes();
        for (int y = 0; y < a.height; ++y)
        {
            if (std::memcmp(a.Row(y), b.Row(y), rowBytes) != 0)
                return false;
        }
        return true;
    }
}

TEST(ImageWatermark, Rgb24BlendsCenterAndKeepsCorners)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(64, 64, 3, 0, true);
    ASSERT_TRUE(src.Valid());

    ImageProcess::WatermarkOptions options = MakeOptions("A");
    Image::ImageBuffer dst;
    ASSERT_EQ(Image::ImWatermark(src, dst, options), IMAGE_ERROR_OK);
    ASSERT_TRUE(dst.Valid());
    EXPECT_EQ(dst.channels, 3);
    EXPECT_EQ(dst.bitDepth, 8);

    EXPECT_GT(RegionSum(dst, 8, 8, 56, 56), 0);
    EXPECT_EQ(RegionSum(dst, 0, 0, 4, 4), 0);
}

TEST(ImageWatermark, RgbaKeepsAlpha)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(32, 32, 4, 0, true);
    ASSERT_TRUE(src.Valid());
    for (int y = 0; y < src.height; ++y)
    {
        unsigned char* row = src.Row(y);
        for (int x = 0; x < src.width; ++x)
            row[x * 4 + 3] = 7;
    }

    ImageProcess::WatermarkOptions options = MakeOptions("A");
    Image::ImageBuffer dst;
    ASSERT_EQ(Image::ImWatermark(src, dst, options), IMAGE_ERROR_OK);
    ASSERT_TRUE(dst.Valid());

    for (int y = 0; y < dst.height; ++y)
    {
        const unsigned char* row = dst.Row(y);
        for (int x = 0; x < dst.width; ++x)
            EXPECT_EQ(row[x * 4 + 3], 7);
    }
    EXPECT_GT(RegionSum(dst, 4, 4, 28, 28), 0);
}

TEST(ImageWatermark, SupportsInPlaceAndStridedBuffers)
{
    Image::ImageBuffer base = Image::ImageBuffer::Alloc(48, 48, 4, 0, true);
    ASSERT_TRUE(base.Valid());
    for (int y = 0; y < base.height; ++y)
    {
        unsigned char* row = base.Row(y);
        for (int x = 0; x < base.width; ++x)
            row[x * 4 + 3] = 200;
    }

    ImageProcess::WatermarkOptions options = MakeOptions("WATERMARK");
    Image::ImageBuffer expected;
    ASSERT_EQ(Image::ImWatermark(base, expected, options), IMAGE_ERROR_OK);

    Image::ImageBuffer inPlace = CloneTight(base);
    ASSERT_TRUE(inPlace.Valid());
    ASSERT_EQ(Image::ImWatermark(inPlace, options), IMAGE_ERROR_OK);
    EXPECT_TRUE(SameRows(expected, inPlace));

    const size_t rowStride = static_cast<size_t>(base.width) * 4u + 12u;
    Image::ImageBuffer srcStrided = Image::ImageBuffer::Alloc(
        base.width, base.height, 4, rowStride, false);
    Image::ImageBuffer dstStrided = Image::ImageBuffer::Alloc(
        base.width, base.height, 4, rowStride, false);
    ASSERT_TRUE(srcStrided.Valid());
    ASSERT_TRUE(dstStrided.Valid());
    for (int y = 0; y < base.height; ++y)
        std::memcpy(srcStrided.Row(y), base.Row(y), base.RowBytes());

    ASSERT_EQ(Image::ImWatermark(srcStrided, dstStrided, options),
        IMAGE_ERROR_OK);
    EXPECT_TRUE(SameRows(expected, dstStrided));
}

TEST(ImageWatermark, LowercaseMatchesUppercase)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(64, 64, 3, 0, true);
    ASSERT_TRUE(src.Valid());

    Image::ImageBuffer lowerDst;
    Image::ImageBuffer upperDst;
    ASSERT_EQ(Image::ImWatermark(src, lowerDst, MakeOptions("watermark")),
        IMAGE_ERROR_OK);
    ASSERT_EQ(Image::ImWatermark(src, upperDst, MakeOptions("WATERMARK")),
        IMAGE_ERROR_OK);
    EXPECT_TRUE(SameRows(lowerDst, upperDst));
}

TEST(ImageWatermark, TilesAcrossQuadrants)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(96, 96, 3, 0, true);
    ASSERT_TRUE(src.Valid());

    ImageProcess::WatermarkOptions options = MakeOptions("A");
    options.height = 0.15f;
    options.tile = true;
    options.tileSpacing = 0.1f;

    Image::ImageBuffer dst;
    ASSERT_EQ(Image::ImWatermark(src, dst, options), IMAGE_ERROR_OK);
    ASSERT_TRUE(dst.Valid());

    EXPECT_GT(RegionSum(dst, 0, 0, 48, 48), 0);
    EXPECT_GT(RegionSum(dst, 48, 0, 96, 48), 0);
    EXPECT_GT(RegionSum(dst, 0, 48, 48, 96), 0);
    EXPECT_GT(RegionSum(dst, 48, 48, 96, 96), 0);
}

TEST(ImageWatermark, RotationChangesCoverage)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(64, 64, 3, 0, true);
    ASSERT_TRUE(src.Valid());

    ImageProcess::WatermarkOptions unrotated = MakeOptions("A");
    ImageProcess::WatermarkOptions rotated = MakeOptions("A");
    rotated.rotationDegrees = 90.0f;

    Image::ImageBuffer a;
    Image::ImageBuffer b;
    ASSERT_EQ(Image::ImWatermark(src, a, unrotated), IMAGE_ERROR_OK);
    ASSERT_EQ(Image::ImWatermark(src, b, rotated), IMAGE_ERROR_OK);
    EXPECT_FALSE(SameRows(a, b));
    EXPECT_GT(RegionSum(a, 0, 0, 64, 64), 0);
    EXPECT_GT(RegionSum(b, 0, 0, 64, 64), 0);
}

TEST(ImageWatermark, RejectsInvalidInputs)
{
    Image::ImageBuffer src = Image::ImageBuffer::Alloc(16, 16, 3, 0, true);
    ASSERT_TRUE(src.Valid());
    Image::ImageBuffer dst;

    ImageProcess::WatermarkOptions emptyText = MakeOptions("A");
    emptyText.text.clear();
    EXPECT_NE(Image::ImWatermark(src, dst, emptyText), IMAGE_ERROR_OK);

    ImageProcess::WatermarkOptions nonAscii = MakeOptions("A");
    nonAscii.text = "\x7f";
    EXPECT_NE(Image::ImWatermark(src, dst, nonAscii), IMAGE_ERROR_OK);

    ImageProcess::WatermarkOptions badOpacity = MakeOptions("A");
    badOpacity.opacity = 0.0f;
    EXPECT_NE(Image::ImWatermark(src, dst, badOpacity), IMAGE_ERROR_OK);

    Image::ImageBuffer badChannels = Image::ImageBuffer::Alloc(
        16, 16, 2, 0, true);
    ImageProcess::WatermarkOptions valid = MakeOptions("A");
    EXPECT_NE(Image::ImWatermark(badChannels, dst, valid),
        IMAGE_ERROR_OK);

    Image::ImageBuffer highDepth = Image::ImageBuffer::Alloc(
        16, 16, 3, 0, true, 16);
    EXPECT_NE(Image::ImWatermark(highDepth, dst, valid), IMAGE_ERROR_OK);

    Image::ImageBuffer wrongSize = Image::ImageBuffer::Alloc(
        8, 8, 3, 0, true);
    EXPECT_NE(Image::ImWatermark(src, wrongSize, valid), IMAGE_ERROR_OK);

    Image::ImageBuffer empty;
    EXPECT_NE(Image::ImWatermark(empty, dst, valid), IMAGE_ERROR_OK);

    ImageProcess::ImageBufferView srcView;
    srcView.data = src.data;
    srcView.width = src.width;
    srcView.height = src.height;
    srcView.format = Format::IMAGE_FORMAT_NV12;
    Image::ImageBuffer rawDst = Image::ImageBuffer::Alloc(
        16, 16, 3, 0, true);
    ImageProcess::ImageBufferView dstView;
    dstView.data = rawDst.data;
    dstView.width = rawDst.width;
    dstView.height = rawDst.height;
    dstView.format = Format::IMAGE_FORMAT_NV12;
    EXPECT_NE(ImageProcess::WatermarkImage(srcView, dstView, valid), 0);
}
