#include "test.h"
#include "imagehdr.h"
#include "imagedefines.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <string>

namespace
{

class Hdr2SdrSourceTest : public TestBase
{
};

void WriteRadianceFile(const char* filename)
{
    static const char header[] =
        "#?RADIANCE\n"
        "FORMAT=32-bit_rle_rgbe\n"
        "\n"
        "-Y 1 +X 2\n";
    static const unsigned char pixels[8] = {
        0, 0, 0, 0,          // black
        127, 127, 127, 130,  // ~2.0 linear
    };

    std::ofstream file(filename, std::ios::binary | std::ios::trunc);
    file.write(header, static_cast<std::streamsize>(sizeof(header) - 1));
    file.write(reinterpret_cast<const char*>(pixels), sizeof(pixels));
}

} // namespace

TEST_F(Hdr2SdrSourceTest, ReadsRadianceWithoutToneMapping)
{
    const char* filename = "ImageViewTest_hdr_source.hdr";
    std::remove(filename);
    WriteRadianceFile(filename);

    ImageHdr::Hdr2SdrSource raw;
    ASSERT_EQ(ImageHdr::ReadHdr2SdrSource(filename, raw), IMAGE_ERROR_OK)
        << ImageHdr::LastHdr2SdrSourceError();

    EXPECT_TRUE(raw.Valid());
    EXPECT_EQ(raw.transfer, ImageHdr::TRANSFER_LINEAR);
    EXPECT_EQ(raw.channels, 3);
    EXPECT_GT(raw.width, 0);
    EXPECT_GT(raw.height, 0);
    EXPECT_EQ(raw.stride,
        raw.width * raw.channels * static_cast<int>(sizeof(float)));
    EXPECT_TRUE(raw.samples16.empty());
    EXPECT_EQ(raw.samplesFloat.size(),
        static_cast<std::size_t>(raw.width) * raw.height * 3);
    EXPECT_FLOAT_EQ(raw.sourcePeakNits, 0.0f);

    const float maxValue = *std::max_element(raw.samplesFloat.begin(),
        raw.samplesFloat.end());
    EXPECT_GT(maxValue, 1.0f);

    std::remove(filename);
}

TEST_F(Hdr2SdrSourceTest, RejectsUnsupportedExtension)
{
    ImageHdr::Hdr2SdrSource raw;
    EXPECT_EQ(ImageHdr::ReadHdr2SdrSource("test_image.png", raw),
        IMAGE_ERROR_FORMAT_NOT_SUPPORTED);
    EXPECT_NE(std::string(ImageHdr::LastHdr2SdrSourceError()).empty(), true);
    EXPECT_FALSE(raw.Valid());
}

TEST_F(Hdr2SdrSourceTest, ReportsMissingRadianceFile)
{
    ImageHdr::Hdr2SdrSource raw;
    EXPECT_EQ(ImageHdr::ReadHdr2SdrSource(
                  std::string(SRC_IMAGE_DIR) + "missing_hdr_source.hdr", raw),
        IMAGE_ERROR_FILE_READ_FAILED);
    EXPECT_NE(std::string(ImageHdr::LastHdr2SdrSourceError()).empty(), true);
    EXPECT_FALSE(raw.Valid());
}
