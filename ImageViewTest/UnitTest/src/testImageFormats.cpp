#include "test.h"
#include "image.h"
#include "imageio.h"
#include "imageformat.h"
#include "imageqoi.h"
#include "imageico.h"
#include "imageicns.h"
#include "imagedds.h"
#include "imagektx.h"
#include "imagedefines.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>

// Encodes RGBA pixels to an in-memory PNG (defined in imageio.cpp via
// STB_IMAGE_WRITE_IMPLEMENTATION; not declared by the vendored header).
extern "C" unsigned char* stbi_write_png_to_mem(const unsigned char* pixels,
                                                int stride_bytes, int x, int y,
                                                int n, int* out_len);

// ============================================================================
// Decoder tests for the added formats: QOI, ICO, ICNS, DDS, KTX.
// Fixtures are synthesized in-memory (or via stb's PNG encoder), written to
// temp files, then decoded through both the module API and ImageReader.
// ============================================================================

using namespace Image;

namespace {

    void writeFile(const char* path, const std::vector<unsigned char>& bytes)
    {
        FILE* fp = fopen(path, "wb");
        ASSERT_NE(fp, nullptr) << "cannot create " << path;
        if (fp) {
            fwrite(bytes.data(), 1, bytes.size(), fp);
            fclose(fp);
        }
    }

    void pushU32LE(std::vector<unsigned char>& v, unsigned int x)
    {
        v.push_back(static_cast<unsigned char>(x & 0xFF));
        v.push_back(static_cast<unsigned char>((x >> 8) & 0xFF));
        v.push_back(static_cast<unsigned char>((x >> 16) & 0xFF));
        v.push_back(static_cast<unsigned char>((x >> 24) & 0xFF));
    }
    void pushU32BE(std::vector<unsigned char>& v, unsigned int x)
    {
        v.push_back(static_cast<unsigned char>((x >> 24) & 0xFF));
        v.push_back(static_cast<unsigned char>((x >> 16) & 0xFF));
        v.push_back(static_cast<unsigned char>((x >> 8) & 0xFF));
        v.push_back(static_cast<unsigned char>(x & 0xFF));
    }
    void pushU16LE(std::vector<unsigned char>& v, unsigned int x)
    {
        v.push_back(static_cast<unsigned char>(x & 0xFF));
        v.push_back(static_cast<unsigned char>((x >> 8) & 0xFF));
    }
    void pushU16BE(std::vector<unsigned char>& v, unsigned int x)
    {
        v.push_back(static_cast<unsigned char>((x >> 8) & 0xFF));
        v.push_back(static_cast<unsigned char>(x & 0xFF));
    }

    // 4x3 RGBA test pattern.
    std::vector<unsigned char> makePattern(int w, int h, int ch)
    {
        std::vector<unsigned char> p(static_cast<size_t>(w) * h * ch);
        for (int i = 0; i < w * h; ++i) {
            p[i * ch + 0] = static_cast<unsigned char>((i * 7 + 3) & 0xFF);
            p[i * ch + 1] = static_cast<unsigned char>((i * 11 + 5) & 0xFF);
            p[i * ch + 2] = static_cast<unsigned char>((i * 13 + 9) & 0xFF);
            if (ch == 4) p[i * ch + 3] = static_cast<unsigned char>((i * 17 + 100) & 0xFF);
        }
        return p;
    }

    std::vector<unsigned char> makeQoi(const std::vector<unsigned char>& px, int w, int h, int ch)
    {
        std::vector<unsigned char> out;
        out.push_back('q'); out.push_back('o'); out.push_back('i'); out.push_back('f');
        pushU32BE(out, static_cast<unsigned int>(w));
        pushU32BE(out, static_cast<unsigned int>(h));
        out.push_back(static_cast<unsigned char>(ch));
        out.push_back(0); // colours 0..1 -> sRGB
        for (int i = 0; i < w * h; ++i) {
            if (ch == 4) {
                out.push_back(0xFF);
                out.push_back(px[i * 4 + 0]);
                out.push_back(px[i * 4 + 1]);
                out.push_back(px[i * 4 + 2]);
                out.push_back(px[i * 4 + 3]);
            } else {
                out.push_back(0xFE);
                out.push_back(px[i * 3 + 0]);
                out.push_back(px[i * 3 + 1]);
                out.push_back(px[i * 3 + 2]);
            }
        }
        for (int i = 0; i < 7; ++i) out.push_back(0x00);
        out.push_back(0x01);
        return out;
    }

    // Minimal uncompressed true-color TGA (top-left origin, BGR/BGRA payload).
    std::vector<unsigned char> makeTga(const std::vector<unsigned char>& px,
                                       int w, int h, int ch)
    {
        std::vector<unsigned char> out;
        out.push_back(0);                       // ID length
        out.push_back(0);                       // color map type
        out.push_back(2);                       // uncompressed true-color
        for (int i = 0; i < 5; ++i) out.push_back(0); // color map spec
        pushU16LE(out, 0);                      // x origin
        pushU16LE(out, 0);                      // y origin
        pushU16LE(out, static_cast<unsigned int>(w));
        pushU16LE(out, static_cast<unsigned int>(h));
        out.push_back(static_cast<unsigned char>(ch * 8));
        out.push_back(static_cast<unsigned char>(ch == 4 ? 0x28 : 0x20));
        for (int i = 0; i < w * h; ++i) {
            const unsigned char* p = px.data() + static_cast<size_t>(i) * ch;
            out.push_back(p[2]); out.push_back(p[1]); out.push_back(p[0]);
            if (ch == 4) out.push_back(p[3]);
        }
        return out;
    }

    // Minimal 8-bit RGB/RGBA PSD with a raw (uncompressed) composite image.
    std::vector<unsigned char> makePsd(const std::vector<unsigned char>& px,
                                       int w, int h, int ch)
    {
        std::vector<unsigned char> out;
        out.push_back('8'); out.push_back('B'); out.push_back('P'); out.push_back('S');
        pushU16BE(out, 1);                      // version
        for (int i = 0; i < 6; ++i) out.push_back(0);
        pushU16BE(out, static_cast<unsigned int>(ch));
        pushU32BE(out, static_cast<unsigned int>(h));
        pushU32BE(out, static_cast<unsigned int>(w));
        pushU16BE(out, 8);                      // bits per channel
        pushU16BE(out, 3);                      // RGB color mode
        pushU32BE(out, 0);                      // color mode data length
        pushU32BE(out, 0);                      // image resources length
        pushU32BE(out, 0);                      // layer/mask info length
        pushU16BE(out, 0);                      // raw image data
        for (int c = 0; c < ch; ++c) {
            for (int i = 0; i < w * h; ++i)
                out.push_back(px[static_cast<size_t>(i) * ch + c]);
        }
        return out;
    }

    // A single 32bpp DIB entry ICO.
    std::vector<unsigned char> makeIco32(const std::vector<unsigned char>& rgba, int w, int h)
    {
        const unsigned int xorStride = ((static_cast<unsigned int>(w) * 32 + 31) / 32) * 4;
        const unsigned int andStride = ((static_cast<unsigned int>(w) + 31) / 32) * 4;
        const unsigned int xorBytes = xorStride * h;
        const unsigned int andBytes = andStride * h;
        const unsigned int dibBytes = 40 + xorBytes + andBytes;

        std::vector<unsigned char> out;
        // ICONDIR
        pushU16LE(out, 0); pushU16LE(out, 1); pushU16LE(out, 1);
        // ICONDIRENTRY
        out.push_back(static_cast<unsigned char>(w));
        out.push_back(static_cast<unsigned char>(h));
        out.push_back(0); out.push_back(0);
        pushU16LE(out, 1);      // planes
        pushU16LE(out, 32);     // bit count
        pushU32LE(out, dibBytes);
        pushU32LE(out, 6 + 16); // offset

        // BITMAPINFOHEADER
        pushU32LE(out, 40);
        pushU32LE(out, static_cast<unsigned int>(w));
        pushU32LE(out, static_cast<unsigned int>(h) * 2);
        pushU16LE(out, 1);
        pushU16LE(out, 32);
        pushU32LE(out, 0); // BI_RGB
        pushU32LE(out, xorBytes);
        pushU32LE(out, 0); pushU32LE(out, 0); pushU32LE(out, 0); pushU32LE(out, 0);

        // XOR data, bottom-up BGRA
        for (int y = h - 1; y >= 0; --y) {
            for (int x = 0; x < w; ++x) {
                const unsigned char* p = rgba.data() + (static_cast<size_t>(y) * w + x) * 4;
                out.push_back(p[2]); out.push_back(p[1]); out.push_back(p[0]); out.push_back(p[3]);
            }
            for (unsigned int b = static_cast<unsigned int>(w) * 4; b < xorStride; ++b) out.push_back(0);
        }
        // AND mask, all opaque
        for (unsigned int b = 0; b < andBytes; ++b) out.push_back(0);
        return out;
    }

    std::vector<unsigned char> makeIcns(const std::vector<unsigned char>& rgba, int w, int h)
    {
        int pngLen = 0;
        unsigned char* png = stbi_write_png_to_mem(rgba.data(), w * 4, w, h, 4, &pngLen);
        std::vector<unsigned char> out;
        if (png) {
            out.push_back('i'); out.push_back('c'); out.push_back('n'); out.push_back('s');
            pushU32BE(out, static_cast<unsigned int>(8 + 8 + pngLen));
            out.push_back('i'); out.push_back('c'); out.push_back('0'); out.push_back('7');
            pushU32BE(out, static_cast<unsigned int>(8 + pngLen));
            out.insert(out.end(), png, png + pngLen);
            free(png);
        }
        return out;
    }

    std::vector<unsigned char> makeDdsRgba(const std::vector<unsigned char>& rgba, int w, int h)
    {
        std::vector<unsigned char> out;
        out.push_back('D'); out.push_back('D'); out.push_back('S'); out.push_back(' ');
        pushU32LE(out, 124);                       // dwSize
        pushU32LE(out, 0x0000100F);                // dwFlags
        pushU32LE(out, static_cast<unsigned int>(h)); // dwHeight
        pushU32LE(out, static_cast<unsigned int>(w)); // dwWidth
        pushU32LE(out, static_cast<unsigned int>(w) * 4); // pitch
        pushU32LE(out, 0);                         // depth
        pushU32LE(out, 0);                         // mipmaps
        for (int i = 0; i < 11; ++i) pushU32LE(out, 0); // reserved
        // DDS_PIXELFORMAT
        pushU32LE(out, 32);
        pushU32LE(out, 0x41);                      // RGB | ALPHAPIXELS
        pushU32LE(out, 0);                         // fourCC
        pushU32LE(out, 32);                        // bit count
        pushU32LE(out, 0x000000FF);                // R
        pushU32LE(out, 0x0000FF00);                // G
        pushU32LE(out, 0x00FF0000);                // B
        pushU32LE(out, 0xFF000000);                // A
        pushU32LE(out, 0x1000);                    // caps
        pushU32LE(out, 0); pushU32LE(out, 0); pushU32LE(out, 0); pushU32LE(out, 0);
        out.insert(out.end(), rgba.begin(), rgba.end());
        return out;
    }

    std::vector<unsigned char> makeDdsFourCC(unsigned int fourCC, int w, int h,
                                             const std::vector<unsigned char>& payload)
    {
        std::vector<unsigned char> out;
        out.push_back('D'); out.push_back('D'); out.push_back('S'); out.push_back(' ');
        pushU32LE(out, 124);
        pushU32LE(out, 0x00081007);
        pushU32LE(out, static_cast<unsigned int>(h));
        pushU32LE(out, static_cast<unsigned int>(w));
        pushU32LE(out, static_cast<unsigned int>(payload.size()));
        pushU32LE(out, 0);
        pushU32LE(out, 0);
        for (int i = 0; i < 11; ++i) pushU32LE(out, 0);
        pushU32LE(out, 32);
        pushU32LE(out, 0x4);          // DDPF_FOURCC
        pushU32LE(out, fourCC);
        pushU32LE(out, 0);            // bit count
        pushU32LE(out, 0); pushU32LE(out, 0); pushU32LE(out, 0); pushU32LE(out, 0);
        pushU32LE(out, 0x1000);       // caps
        pushU32LE(out, 0); pushU32LE(out, 0); pushU32LE(out, 0); pushU32LE(out, 0);
        out.insert(out.end(), payload.begin(), payload.end());
        return out;
    }

    std::vector<unsigned char> makeKtxRgba(const std::vector<unsigned char>& rgba, int w, int h)
    {
        std::vector<unsigned char> out;
        const unsigned char id[12] = { 0xAB, 'K', 'T', 'X', ' ', '1', '1', 0xBB, 0x0D, 0x0A, 0x1A, 0x0A };
        out.insert(out.end(), id, id + 12);
        pushU32LE(out, 0x04030201);        // endianness
        pushU32LE(out, 0x1401);            // GL_UNSIGNED_BYTE
        pushU32LE(out, 1);                 // type size
        pushU32LE(out, 0x1908);            // GL_RGBA
        pushU32LE(out, 0x8058);            // GL_RGBA8
        pushU32LE(out, 0x1908);            // GL_RGBA
        pushU32LE(out, static_cast<unsigned int>(w));
        pushU32LE(out, static_cast<unsigned int>(h));
        pushU32LE(out, 0);                 // depth
        pushU32LE(out, 0);                 // array elements
        pushU32LE(out, 1);                 // faces
        pushU32LE(out, 1);                 // mip levels
        pushU32LE(out, 0);                 // key/value bytes
        pushU32LE(out, static_cast<unsigned int>(rgba.size()));
        out.insert(out.end(), rgba.begin(), rgba.end());
        return out;
    }

    // Decode through ImageReader and verify dimensions + exact pixels.
    void expectReaderDecodes(const char* path, const std::vector<unsigned char>& expected,
                             int w, int h, int ch)
    {
        ImageIO::ImageReader reader;
        ASSERT_TRUE(reader.Load(path)) << "load failed: " << path;
        unsigned char* buf = nullptr;
        ASSERT_EQ(reader.ReadFrame(buf), IMAGE_ERROR_OK) << "decode failed: " << path;
        ASSERT_NE(buf, nullptr);
        EXPECT_EQ(reader.getWidth(), w);
        EXPECT_EQ(reader.getHeight(), h);
        EXPECT_EQ(reader.getChannels(), ch);
        EXPECT_EQ(std::memcmp(buf, expected.data(), expected.size()), 0);
    }

} // namespace

TEST(ImageFormats, QoiDecode)
{
    const int w = 4, h = 3;
    auto src = makePattern(w, h, 4);
    writeFile("test_fmt.qoi", makeQoi(src, w, h, 4));

    Image::ImageBuffer buf;
    ASSERT_EQ(QoiRead("test_fmt.qoi", buf), IMAGE_ERROR_OK);
    ASSERT_TRUE(buf.Valid());
    EXPECT_EQ(buf.width, w); EXPECT_EQ(buf.height, h); EXPECT_EQ(buf.channels, 4);
    EXPECT_EQ(std::memcmp(buf.data, src.data(), src.size()), 0);

    expectReaderDecodes("test_fmt.qoi", src, w, h, 4);
    remove("test_fmt.qoi");
}

TEST(ImageFormats, TgaWriteReadRoundTrip)
{
    const int w = 4, h = 3;
    auto src = makePattern(w, h, 4);

    Image::Mat mat(w, h, Format::IMAGE_FORMAT_RGBA);
    std::memcpy(mat.Data(), src.data(), src.size());
    ASSERT_EQ(Image::ImWrite("test_fmt.tga", mat, Format::IMAGE_FORMAT_TGA),
              IMAGE_ERROR_OK);

    expectReaderDecodes("test_fmt.tga", src, w, h, 4);
    remove("test_fmt.tga");
}

TEST(ImageFormats, PsdCompositeDecode)
{
    const int w = 4, h = 3;
    auto src = makePattern(w, h, 4);
    for (int i = 0; i < w * h; ++i)
        src[i * 4 + 3] = 255; // stb's PSD loader always returns RGBA
    writeFile("test_fmt.psd", makePsd(src, w, h, 4));

    expectReaderDecodes("test_fmt.psd", src, w, h, 4);
    remove("test_fmt.psd");
}

TEST(ImageFormats, QoiWriteReadRoundTrip)
{
    const int w = 4, h = 3;
    auto src = makePattern(w, h, 4);

    Image::Mat mat(w, h, Format::IMAGE_FORMAT_RGBA);
    std::memcpy(mat.Data(), src.data(), src.size());
    ASSERT_EQ(Image::ImWrite("test_fmt_qoi_write.qoi", mat,
                             Format::IMAGE_FORMAT_QOI),
              IMAGE_ERROR_OK);

    expectReaderDecodes("test_fmt_qoi_write.qoi", src, w, h, 4);
    remove("test_fmt_qoi_write.qoi");
}

TEST(ImageFormats, QoiWriteRgbAndInvalidChannels)
{
    const int w = 4, h = 3;
    auto rgb = makePattern(w, h, 3);
    ASSERT_EQ(QoiWrite("test_fmt_qoi_rgb.qoi", w, h, 3, rgb.data()),
              IMAGE_ERROR_OK);

    Image::ImageBuffer buf;
    ASSERT_EQ(QoiRead("test_fmt_qoi_rgb.qoi", buf), IMAGE_ERROR_OK);
    ASSERT_TRUE(buf.Valid());
    EXPECT_EQ(buf.channels, 3);
    EXPECT_EQ(std::memcmp(buf.data, rgb.data(), rgb.size()), 0);
    remove("test_fmt_qoi_rgb.qoi");

    EXPECT_EQ(QoiWrite("test_fmt_qoi_bad.qoi", w, h, 1, rgb.data()),
              IMAGE_ERROR_FORMAT_NOT_SUPPORTED);
}

TEST(ImageFormats, IcoDib32Decode)
{
    const int w = 2, h = 2;
    auto src = makePattern(w, h, 4);
    writeFile("test_fmt.ico", makeIco32(src, w, h));

    Image::ImageBuffer buf;
    ASSERT_EQ(IcoRead("test_fmt.ico", buf), IMAGE_ERROR_OK);
    ASSERT_TRUE(buf.Valid());
    EXPECT_EQ(buf.width, w); EXPECT_EQ(buf.height, h); EXPECT_EQ(buf.channels, 4);
    EXPECT_EQ(std::memcmp(buf.data, src.data(), src.size()), 0);

    expectReaderDecodes("test_fmt.ico", src, w, h, 4);
    remove("test_fmt.ico");
}

TEST(ImageFormats, IcnsPngDecode)
{
    const int w = 4, h = 3;
    auto src = makePattern(w, h, 4);
    auto icns = makeIcns(src, w, h);
    ASSERT_FALSE(icns.empty()) << "PNG encoder unavailable";
    writeFile("test_fmt.icns", icns);

    Image::ImageBuffer buf;
    ASSERT_EQ(IcnsRead("test_fmt.icns", buf), IMAGE_ERROR_OK);
    ASSERT_TRUE(buf.Valid());
    EXPECT_EQ(buf.width, w); EXPECT_EQ(buf.height, h); EXPECT_EQ(buf.channels, 4);
    EXPECT_EQ(std::memcmp(buf.data, src.data(), src.size()), 0);

    expectReaderDecodes("test_fmt.icns", src, w, h, 4);
    remove("test_fmt.icns");
}

TEST(ImageFormats, DdsRgbaDecode)
{
    const int w = 4, h = 3;
    auto src = makePattern(w, h, 4);
    writeFile("test_fmt.dds", makeDdsRgba(src, w, h));

    Image::ImageBuffer buf;
    ASSERT_EQ(DdsRead("test_fmt.dds", buf), IMAGE_ERROR_OK);
    ASSERT_TRUE(buf.Valid());
    EXPECT_EQ(buf.width, w); EXPECT_EQ(buf.height, h); EXPECT_EQ(buf.channels, 4);
    EXPECT_EQ(std::memcmp(buf.data, src.data(), src.size()), 0);

    expectReaderDecodes("test_fmt.dds", src, w, h, 4);
    remove("test_fmt.dds");
}

TEST(ImageFormats, DdsDxt1Decode)
{
    // c0 = 0xF800 (red, 565), c1 = 0x0000; c0 > c1 and all indices 0 => solid red.
    std::vector<unsigned char> payload = { 0x00, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    const unsigned int fourCC = static_cast<unsigned int>('D') | (static_cast<unsigned int>('X') << 8) |
                                (static_cast<unsigned int>('T') << 16) | (static_cast<unsigned int>('1') << 24);
    writeFile("test_fmt_dxt1.dds", makeDdsFourCC(fourCC, 4, 4, payload));

    Image::ImageBuffer buf;
    ASSERT_EQ(DdsRead("test_fmt_dxt1.dds", buf), IMAGE_ERROR_OK);
    ASSERT_TRUE(buf.Valid());
    EXPECT_EQ(buf.width, 4); EXPECT_EQ(buf.height, 4); EXPECT_EQ(buf.channels, 4);
    for (int i = 0; i < 16; ++i) {
        EXPECT_EQ(buf.data[i * 4 + 0], 255) << i;
        EXPECT_EQ(buf.data[i * 4 + 1], 0) << i;
        EXPECT_EQ(buf.data[i * 4 + 2], 0) << i;
        EXPECT_EQ(buf.data[i * 4 + 3], 255) << i;
    }
    remove("test_fmt_dxt1.dds");
}

TEST(ImageFormats, DdsDxt5Decode)
{
    // a0=255 (index 0 => opaque), color block solid red.
    std::vector<unsigned char> payload = {
        0xFF, 0x00,                    // a0, a1
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // alpha indices (all 0)
        0x00, 0xF8, 0x00, 0x00,        // c0, c1
        0x00, 0x00, 0x00, 0x00         // color indices (all 0)
    };
    const unsigned int fourCC = static_cast<unsigned int>('D') | (static_cast<unsigned int>('X') << 8) |
                                (static_cast<unsigned int>('T') << 16) | (static_cast<unsigned int>('5') << 24);
    writeFile("test_fmt_dxt5.dds", makeDdsFourCC(fourCC, 4, 4, payload));

    Image::ImageBuffer buf;
    ASSERT_EQ(DdsRead("test_fmt_dxt5.dds", buf), IMAGE_ERROR_OK);
    ASSERT_TRUE(buf.Valid());
    EXPECT_EQ(buf.width, 4); EXPECT_EQ(buf.height, 4); EXPECT_EQ(buf.channels, 4);
    for (int i = 0; i < 16; ++i) {
        EXPECT_EQ(buf.data[i * 4 + 0], 255) << i;
        EXPECT_EQ(buf.data[i * 4 + 1], 0) << i;
        EXPECT_EQ(buf.data[i * 4 + 2], 0) << i;
        EXPECT_EQ(buf.data[i * 4 + 3], 255) << i;
    }
    remove("test_fmt_dxt5.dds");
}

TEST(ImageFormats, KtxRgbaDecode)
{
    const int w = 4, h = 3;
    auto src = makePattern(w, h, 4);
    writeFile("test_fmt.ktx", makeKtxRgba(src, w, h));

    Image::ImageBuffer buf;
    ASSERT_EQ(KtxRead("test_fmt.ktx", buf), IMAGE_ERROR_OK);
    ASSERT_TRUE(buf.Valid());
    EXPECT_EQ(buf.width, w); EXPECT_EQ(buf.height, h); EXPECT_EQ(buf.channels, 4);
    EXPECT_EQ(std::memcmp(buf.data, src.data(), src.size()), 0);

    expectReaderDecodes("test_fmt.ktx", src, w, h, 4);
    remove("test_fmt.ktx");
}

TEST(ImageFormats, FormatCapabilityQuery)
{
    // File formats with an encoder must be writable; decode-only ones not.
    EXPECT_TRUE(Format::IsFormatReadable(Format::IMAGE_FORMAT_PNG));
    EXPECT_TRUE(Format::IsFormatWritable(Format::IMAGE_FORMAT_PNG));

    EXPECT_TRUE(Format::IsFormatReadable(Format::IMAGE_FORMAT_QOI));
    EXPECT_TRUE(Format::IsFormatWritable(Format::IMAGE_FORMAT_QOI));
    EXPECT_TRUE(Format::IsFormatReadable(Format::IMAGE_FORMAT_TGA));
    EXPECT_TRUE(Format::IsFormatWritable(Format::IMAGE_FORMAT_TGA));
    EXPECT_TRUE(Format::IsFormatReadable(Format::IMAGE_FORMAT_PSD));
    EXPECT_FALSE(Format::IsFormatWritable(Format::IMAGE_FORMAT_PSD));
    EXPECT_FALSE(Format::IsFormatWritable(Format::IMAGE_FORMAT_HEIF));
    EXPECT_TRUE(Format::IsFormatReadable(Format::IMAGE_FORMAT_ICO));
    EXPECT_FALSE(Format::IsFormatWritable(Format::IMAGE_FORMAT_ICO));
    EXPECT_TRUE(Format::IsFormatReadable(Format::IMAGE_FORMAT_ICNS));
    EXPECT_FALSE(Format::IsFormatWritable(Format::IMAGE_FORMAT_ICNS));
    EXPECT_TRUE(Format::IsFormatReadable(Format::IMAGE_FORMAT_DDS));
    EXPECT_FALSE(Format::IsFormatWritable(Format::IMAGE_FORMAT_DDS));
    EXPECT_TRUE(Format::IsFormatReadable(Format::IMAGE_FORMAT_KTX));
    EXPECT_FALSE(Format::IsFormatWritable(Format::IMAGE_FORMAT_KTX));

    // RAW is decode-only; unknown formats have no capability.
    EXPECT_FALSE(Format::IsFormatWritable(Format::IMAGE_FORMAT_RAW));
    EXPECT_EQ(Format::GetFormatCapability(Format::IMAGE_FORMAT_NONE), 0u);
    EXPECT_FALSE(Format::IsFormatReadable(Format::IMAGE_FORMAT_NONE));

    std::vector<int> writable = Format::QueryWritableFormats();
    std::vector<int> readable = Format::QueryReadableFormats();

    EXPECT_NE(Format::GetFormatIndexIn(writable, Format::IMAGE_FORMAT_QOI), -1);
    EXPECT_NE(Format::GetFormatIndexIn(writable, Format::IMAGE_FORMAT_TGA), -1);
    EXPECT_EQ(Format::GetFormatIndexIn(writable, Format::IMAGE_FORMAT_PSD), -1);
    EXPECT_EQ(Format::GetFormatIndexIn(writable, Format::IMAGE_FORMAT_HEIF), -1);
    EXPECT_EQ(Format::GetFormatIndexIn(writable, Format::IMAGE_FORMAT_ICO), -1);
    EXPECT_EQ(Format::GetFormatIndexIn(writable, Format::IMAGE_FORMAT_KTX), -1);
    EXPECT_EQ(Format::GetFormatIndexIn(writable, Format::IMAGE_FORMAT_RAW), -1);
    EXPECT_NE(Format::GetFormatIndexIn(writable, Format::IMAGE_FORMAT_PNG), -1);
    EXPECT_NE(Format::GetFormatIndexIn(readable, Format::IMAGE_FORMAT_QOI), -1);
    EXPECT_NE(Format::GetFormatIndexIn(readable, Format::IMAGE_FORMAT_TGA), -1);
    EXPECT_NE(Format::GetFormatIndexIn(readable, Format::IMAGE_FORMAT_PSD), -1);
    EXPECT_EQ(Format::GetFormatIndexIn(readable, Format::IMAGE_FORMAT_NONE), -1);

    // Every listed format must report the corresponding capability.
    for (int f : writable) EXPECT_TRUE(Format::IsFormatWritable(f)) << f;
    for (int f : readable) EXPECT_TRUE(Format::IsFormatReadable(f)) << f;

    // High-bit-depth HEIF/AVIF are explicit formats (not capability flags).
    EXPECT_TRUE(Format::IsNormalFormat(Format::IMAGE_FORMAT_HEIF_10));
    EXPECT_TRUE(Format::IsNormalFormat(Format::IMAGE_FORMAT_AVIF_12));
    EXPECT_TRUE(Format::IsHighBitDepthFormat(Format::IMAGE_FORMAT_HEIF_10));
    EXPECT_TRUE(Format::IsHighBitDepthFormat(Format::IMAGE_FORMAT_AVIF_12));
    EXPECT_FALSE(Format::IsHighBitDepthFormat(Format::IMAGE_FORMAT_HEIF));
    EXPECT_EQ(Format::GetHighBitDepth(Format::IMAGE_FORMAT_HEIF_10), 10);
    EXPECT_EQ(Format::GetHighBitDepth(Format::IMAGE_FORMAT_AVIF_12), 12);
    EXPECT_EQ(Format::GetHighBitDepth(Format::IMAGE_FORMAT_PNG), 0);
    EXPECT_EQ(Format::GetBaseFormat(Format::IMAGE_FORMAT_HEIF_12),
              Format::IMAGE_FORMAT_HEIF);
    EXPECT_EQ(Format::GetBaseFormat(Format::IMAGE_FORMAT_AVIF_10),
              Format::IMAGE_FORMAT_AVIF);
    EXPECT_EQ(Format::GetImageDepth(Format::IMAGE_FORMAT_HEIF_10), 10u);
    EXPECT_EQ(Format::GetImageDepth(Format::IMAGE_FORMAT_AVIF_12), 12u);
}

TEST(ImageFormats, ImProbeMapsNewFormats)
{
    const int w = 2, h = 2;
    auto src = makePattern(w, h, 4);

    struct { const char* path; std::vector<unsigned char> bytes; int expect; bool checkDims; } cases[] = {
        { "probe.qoi", makeQoi(src, w, h, 4), Format::IMAGE_FORMAT_QOI, true },
        { "probe.tga", makeTga(src, w, h, 4), Format::IMAGE_FORMAT_TGA, true },
        { "probe.psd", makePsd(makePattern(w, h, 3), w, h, 3), Format::IMAGE_FORMAT_PSD, true },
        { "probe.ico", makeIco32(src, w, h), Format::IMAGE_FORMAT_ICO, true },
        { "probe.icns", std::vector<unsigned char>{}, Format::IMAGE_FORMAT_ICNS, false },
        { "probe.dds", makeDdsRgba(src, w, h), Format::IMAGE_FORMAT_DDS, true },
        { "probe.ktx", makeKtxRgba(src, w, h), Format::IMAGE_FORMAT_KTX, true },
    };
    cases[4].bytes = makeIcns(src, w, h);

    for (auto& c : cases) {
        ASSERT_FALSE(c.bytes.empty()) << c.path;
        writeFile(c.path, c.bytes);
        int pw = 0, ph = 0, pch = 0, fmt = 0;
        unsigned long size = 0;
        EXPECT_EQ(ImProbe(c.path, pw, ph, pch, fmt, size), 0) << c.path;
        EXPECT_EQ(fmt, c.expect) << c.path;
        // imageinfo reports the ICNS canonical size (type-map based), not the
        // embedded PNG's, so dimensions are only checked for the others.
        if (c.checkDims) {
            EXPECT_EQ(pw, w) << c.path;
            EXPECT_EQ(ph, h) << c.path;
        }
        remove(c.path);
    }
}
