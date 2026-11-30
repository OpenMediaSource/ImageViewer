#include "test.h"
#include "imagemetadata.h"
#include "metadatareader.h"
#include "imageformat.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

// ============================================================================
// Metadata parser / reader tests.
//
// The parser is exercised with hand-built TIFF buffers (no external files) so
// the test is self-contained. The dispatcher is exercised through small
// temporary files for TIFF, JPEG (APP1) and PNG (eXIf).
// ============================================================================

namespace
{
    void PutU16(std::vector<uint8_t>& b, std::size_t off, uint16_t v)
    {
        b[off] = static_cast<uint8_t>(v & 0xFF);
        b[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    }

    void PutU32(std::vector<uint8_t>& b, std::size_t off, uint32_t v)
    {
        b[off] = static_cast<uint8_t>(v & 0xFF);
        b[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
        b[off + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
        b[off + 3] = static_cast<uint8_t>((v >> 24) & 0xFF);
    }

    void PutBe32(std::vector<uint8_t>& b, std::size_t off, uint32_t v)
    {
        b[off] = static_cast<uint8_t>((v >> 24) & 0xFF);
        b[off + 1] = static_cast<uint8_t>((v >> 16) & 0xFF);
        b[off + 2] = static_cast<uint8_t>((v >> 8) & 0xFF);
        b[off + 3] = static_cast<uint8_t>(v & 0xFF);
    }

    // Little-endian TIFF with Make="ACME", Model="X1", Orientation=6 and an
    // Exif IFD holding ExposureTime=1/250 and FNumber=28/10.
    std::vector<uint8_t> MakeTiff()
    {
        std::vector<uint8_t> b(113, 0);
        b[0] = 'I'; b[1] = 'I'; b[2] = 0x2A; b[3] = 0x00;
        PutU32(b, 4, 8);

        // IFD0 at 8: count + 4 entries + next pointer.
        PutU16(b, 8, 4);
        std::size_t e = 10;
        // Make -> string at offset 62.
        PutU16(b, e + 0, 0x010F); PutU16(b, e + 2, 2);
        PutU32(b, e + 4, 5); PutU32(b, e + 8, 62);
        e += 12;
        // Model -> inline "X1\0".
        PutU16(b, e + 0, 0x0110); PutU16(b, e + 2, 2);
        PutU32(b, e + 4, 3);
        b[e + 8] = 'X'; b[e + 9] = '1'; b[e + 10] = 0; b[e + 11] = 0;
        e += 12;
        // Orientation -> SHORT 6 (inline).
        PutU16(b, e + 0, 0x0112); PutU16(b, e + 2, 3);
        PutU32(b, e + 4, 1); PutU16(b, e + 8, 6);
        e += 12;
        // ExifIFD pointer -> offset 67.
        PutU16(b, e + 0, 0x8769); PutU16(b, e + 2, 4);
        PutU32(b, e + 4, 1); PutU32(b, e + 8, 67);
        e += 12;
        PutU32(b, e, 0);   // no next IFD

        // "ACME\0" at 62 (IFD0 ends exactly at 62).
        b[62] = 'A'; b[63] = 'C'; b[64] = 'M'; b[65] = 'E'; b[66] = 0;

        // Exif IFD at 67: count + 2 entries + next pointer.
        PutU16(b, 67, 2);
        std::size_t x = 69;
        PutU16(b, x + 0, 0x829A); PutU16(b, x + 2, 5);
        PutU32(b, x + 4, 1); PutU32(b, x + 8, 97);
        x += 12;
        PutU16(b, x + 0, 0x829D); PutU16(b, x + 2, 5);
        PutU32(b, x + 4, 1); PutU32(b, x + 8, 105);
        x += 12;
        PutU32(b, x, 0);

        // ExposureTime 1/250 at 97, FNumber 28/10 at 105.
        PutU32(b, 97, 1);  PutU32(b, 101, 250);
        PutU32(b, 105, 28); PutU32(b, 109, 10);
        return b;
    }

    std::string WriteTemp(const char* name, const std::vector<uint8_t>& bytes)
    {
        const std::string path = std::string("test_metadata_") + name;
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
        out.close();
        return path;
    }

    std::vector<uint8_t> WrapJpeg(const std::vector<uint8_t>& tiff)
    {
        std::vector<uint8_t> b;
        b.push_back(0xFF); b.push_back(0xD8);   // SOI
        b.push_back(0xFF); b.push_back(0xE1);   // APP1
        const uint32_t segLen = static_cast<uint32_t>(tiff.size()) + 8;
        b.push_back(static_cast<uint8_t>((segLen >> 8) & 0xFF));
        b.push_back(static_cast<uint8_t>(segLen & 0xFF));
        const char exifTag[6] = { 'E', 'x', 'i', 'f', 0, 0 };
        b.insert(b.end(), exifTag, exifTag + 6);
        b.insert(b.end(), tiff.begin(), tiff.end());
        b.push_back(0xFF); b.push_back(0xD9);   // EOI
        return b;
    }

    std::vector<uint8_t> WrapPng(const std::vector<uint8_t>& tiff)
    {
        std::vector<uint8_t> b = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
        const std::size_t len = b.size();
        b.resize(len + 4 + 4 + tiff.size() + 4);
        PutBe32(b, len, static_cast<uint32_t>(tiff.size()));
        b[len + 4] = 'e'; b[len + 5] = 'X'; b[len + 6] = 'I'; b[len + 7] = 'f';
        for (std::size_t i = 0; i < tiff.size(); ++i)
            b[len + 8 + i] = tiff[i];
        // Trailing 4 bytes stay zero (CRC is not validated by the scanner).
        return b;
    }
} // namespace

TEST(ImageMetadata, ParsesLittleEndianTiff)
{
    const std::vector<uint8_t> b = MakeTiff();
    Image::ImageMetadata m;
    ASSERT_TRUE(Image::ParseExifTiff(b.data(), b.size(), m));
    EXPECT_TRUE(m.hasExif);
    EXPECT_EQ(m.make, "ACME");
    EXPECT_EQ(m.model, "X1");
    EXPECT_EQ(m.orientation, 6);
    EXPECT_EQ(m.exposureTime, "1/250");
    EXPECT_NEAR(m.fNumber, 2.8, 1e-6);
}

TEST(ImageMetadata, SkipsExifPrefix)
{
    const std::vector<uint8_t> tiff = MakeTiff();
    std::vector<uint8_t> b = { 'E', 'x', 'i', 'f', 0, 0 };
    b.insert(b.end(), tiff.begin(), tiff.end());

    Image::ImageMetadata m;
    ASSERT_TRUE(Image::ParseExifTiff(b.data(), b.size(), m));
    EXPECT_EQ(m.make, "ACME");
}

TEST(ImageMetadata, ParsesEmptyBigEndianHeader)
{
    // "MM\0*", IFD0 offset 8, zero entries, no next IFD.
    const std::vector<uint8_t> b = {
        'M', 'M', 0x00, 0x2A, 0x00, 0x00, 0x00, 0x08,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    Image::ImageMetadata m;
    EXPECT_TRUE(Image::ParseExifTiff(b.data(), b.size(), m));
    EXPECT_TRUE(m.hasExif);
}

TEST(ImageMetadata, RejectsMalformedInput)
{
    Image::ImageMetadata m;
    const uint8_t garbage[4] = { 0x01, 0x02, 0x03, 0x04 };
    EXPECT_FALSE(Image::ParseExifTiff(garbage, sizeof(garbage), m));
    EXPECT_FALSE(Image::ParseExifTiff(nullptr, 0, m));

    // Truncated header (claims IFD0 at 8 but stops early).
    const uint8_t truncated[8] = { 'I', 'I', 0x2A, 0x00, 0x08, 0x00, 0x00, 0x00 };
    EXPECT_FALSE(Image::ParseExifTiff(truncated, sizeof(truncated), m));
}

TEST(ImageMetadata, DispatcherReadsTiff)
{
    const std::vector<uint8_t> tiff = MakeTiff();
    const std::string path = WriteTemp("scan.tif", tiff);

    Image::ImageMetadata m;
    const int rc = Image::ReadImageMetadata(
        path.c_str(), Format::IMAGE_FORMAT_TIFF, m);
    std::remove(path.c_str());

    EXPECT_EQ(rc, 0);
    EXPECT_EQ(m.make, "ACME");
    EXPECT_EQ(m.model, "X1");
    EXPECT_EQ(m.orientation, 6);
}

TEST(ImageMetadata, DispatcherReadsJpegApp1)
{
    const std::vector<uint8_t> jpeg = WrapJpeg(MakeTiff());
    const std::string path = WriteTemp("scan.jpg", jpeg);

    Image::ImageMetadata m;
    const int rc = Image::ReadImageMetadata(
        path.c_str(), Format::IMAGE_FORMAT_JPEG, m);
    std::remove(path.c_str());

    EXPECT_EQ(rc, 0);
    EXPECT_EQ(m.make, "ACME");
    EXPECT_EQ(m.orientation, 6);
}

TEST(ImageMetadata, DispatcherReadsPngExif)
{
    const std::vector<uint8_t> png = WrapPng(MakeTiff());
    const std::string path = WriteTemp("scan.png", png);

    Image::ImageMetadata m;
    const int rc = Image::ReadImageMetadata(
        path.c_str(), Format::IMAGE_FORMAT_PNG, m);
    std::remove(path.c_str());

    EXPECT_EQ(rc, 0);
    EXPECT_EQ(m.make, "ACME");
    EXPECT_EQ(m.model, "X1");
}

TEST(ImageMetadata, DispatcherRejectsUnknownFormat)
{
    Image::ImageMetadata m;
    const int rc = Image::ReadImageMetadata(
        "does_not_exist.bin", Format::IMAGE_FORMAT_BMP, m);
    EXPECT_NE(rc, 0);
    EXPECT_FALSE(m.hasExif);
}
