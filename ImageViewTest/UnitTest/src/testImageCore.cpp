#include "test.h"
#include "image.h"
#include "imageformat.h"
#include "imageppm.h"
#include "imagetiff.h"
#include "imageio.h"
#include "stb_image_write.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <fstream>
#include <vector>

using namespace Image;
using namespace Format;

// ============================================================================
// Regression tests for the P0 fixes:
//   - Mat::Clone() (format/depth/ROI preservation, YUV flat-copy)
//   - Mat(cols, rows, ImgFormat) owning constructor (YUV444/YUVA allocation)
//   - PPM P4 packed read/write round trip
//   - TIFF multi-sample interleaved decode
//   - ImRead ownership (Mat keeps its buffer across subsequent reads)
// ============================================================================

static void fillPattern(std::vector<unsigned char>& buf, int seed)
{
    for (size_t i = 0; i < buf.size(); ++i)
        buf[i] = static_cast<unsigned char>((i * 7 + seed) & 0xFF);
}

static std::string sourceImagePath(const char* name)
{
    std::string file = __FILE__;
    size_t slash = file.find_last_of("/\\");
    std::string dir = (slash == std::string::npos) ? "." : file.substr(0, slash);
    return dir + "/../../../resource/testImage/" + name;
}

// ---------- Mat::Clone() ----------

TEST(ImageCore, MatCloneInterleaved8U)
{
    Mat src(5, 3, 3, CV_8U);            // cols=5, rows=3, 3 channels
    for (int r = 0; r < src.Rows(); ++r)
        for (int c = 0; c < src.Cols(); ++c)
            for (int ch = 0; ch < src.Channels(); ++ch)
                src.At<unsigned char>(r, c, ch) =
                    static_cast<unsigned char>(r * 31 + c * 7 + ch);

    Mat dst = src.Clone();
    ASSERT_FALSE(dst.Empty());
    EXPECT_EQ(dst.Rows(), 3);
    EXPECT_EQ(dst.Cols(), 5);
    EXPECT_EQ(dst.Channels(), 3);
    EXPECT_EQ(dst.Depth(), CV_8U);
    EXPECT_TRUE(src.IsContinuous());
    EXPECT_TRUE(dst.IsContinuous());
    EXPECT_EQ(src.Step(), 5 * 3);
    EXPECT_EQ(dst.Step(), 5 * 3);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 5; ++c)
            for (int ch = 0; ch < 3; ++ch)
                ASSERT_EQ(dst.At<unsigned char>(r, c, ch),
                          src.At<unsigned char>(r, c, ch))
                    << "at " << r << "," << c << "," << ch;
}

TEST(ImageCore, MatClonePreservesFormat)
{
    std::vector<unsigned char> buf(4 * 3 * 3);
    fillPattern(buf, 1);

    Mat view(4, 3, IMAGE_FORMAT_RGB24, buf.data());   // non-owning wrap
    ASSERT_TRUE(view.Format() == IMAGE_FORMAT_RGB24);

    Mat own = view.Clone();                            // owning deep copy
    EXPECT_EQ(own.Format(), static_cast<int>(IMAGE_FORMAT_RGB24));
    EXPECT_EQ(own.Rows(), 3);
    EXPECT_EQ(own.Cols(), 4);
    EXPECT_EQ(own.Channels(), 3);
    EXPECT_NE(own.Data(), buf.data());
    EXPECT_EQ(std::memcmp(own.Data(), buf.data(), buf.size()), 0);
}

TEST(ImageCore, MatClonePreservesDepth)
{
    Mat src(3, 2, 1, CV_32F);
    for (int r = 0; r < src.Rows(); ++r)
        for (int c = 0; c < src.Cols(); ++c)
            src.At<float>(r, c) = r * 10.0f + c;

    Mat dst = src.Clone();
    EXPECT_EQ(dst.Depth(), CV_32F);
    EXPECT_EQ(dst.Rows(), 2);
    EXPECT_EQ(dst.Cols(), 3);
    EXPECT_EQ(dst.Channels(), 1);
    EXPECT_FLOAT_EQ(dst.At<float>(1, 2), 12.0f);
}

TEST(ImageCore, MatRoiClone)
{
    Mat parent(4, 4, 1, CV_8U);
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            parent.At<unsigned char>(r, c) = static_cast<unsigned char>(r * 4 + c);

    Mat roi(parent, 1, 3, 1, 3);        // rows 1..2, cols 1..2
    EXPECT_EQ(roi.Depth(), CV_8U);      // was indeterminate before the fix
    EXPECT_EQ(roi.Format(), parent.Format());
    EXPECT_EQ(roi.Rows(), 2);
    EXPECT_EQ(roi.Cols(), 2);
    EXPECT_EQ(roi.At<unsigned char>(0, 0), 5);    // parent(1,1)
    EXPECT_EQ(roi.At<unsigned char>(1, 1), 10);   // parent(2,2)

    Mat copy = roi.Clone();
    EXPECT_EQ(copy.Depth(), CV_8U);
    EXPECT_EQ(copy.Rows(), 2);
    EXPECT_EQ(copy.Cols(), 2);
    EXPECT_EQ(copy.At<unsigned char>(0, 0), 5);
    EXPECT_EQ(copy.At<unsigned char>(1, 1), 10);
}

TEST(ImageCore, MatOwnedConstructorIsContinuous)
{
    Mat src(5, 3, 3, CV_8U);
    EXPECT_EQ(src.Rows(), 3);
    EXPECT_EQ(src.Cols(), 5);
    EXPECT_TRUE(src.IsContinuous());
    EXPECT_EQ(src.Step(), 5 * 3);

    auto& m = src.GetEigenMatrix<uint8_t>();
    EXPECT_EQ(m.rows(), 3);
    EXPECT_EQ(m.cols(), 15);

    Mat f(9, 2, 1, CV_32F);
    EXPECT_TRUE(f.IsContinuous());
    auto& fm = f.GetEigenMatrix<float>();
    EXPECT_EQ(fm.rows(), 2);
    EXPECT_EQ(fm.cols(), 9);
}

TEST(ImageCore, MatEigenConstructorIsContinuous)
{
    Eigen::Matrix<uint8_t, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor> e(3, 15);
    for (int r = 0; r < e.rows(); ++r)
        for (int c = 0; c < e.cols(); ++c)
            e(r, c) = static_cast<uint8_t>((r * 15 + c) & 0xFF);

    Mat src(5, 3, 3, e);
    EXPECT_EQ(src.Rows(), 3);
    EXPECT_EQ(src.Cols(), 5);
    EXPECT_TRUE(src.IsContinuous());
    auto& m = src.GetEigenMatrix<uint8_t>();
    EXPECT_EQ(m.rows(), 3);
    EXPECT_EQ(m.cols(), 15);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 5; ++c)
            for (int ch = 0; ch < 3; ++ch)
                EXPECT_EQ(src.At<unsigned char>(r, c, ch), e(r, c * 3 + ch));
}

TEST(ImageCore, ImWriteRoiPng)
{
    Mat parent(6, 5, 3, CV_8U);
    for (int r = 0; r < parent.Rows(); ++r)
        for (int c = 0; c < parent.Cols(); ++c)
            for (int ch = 0; ch < parent.Channels(); ++ch)
                parent.At<unsigned char>(r, c, ch) =
                    static_cast<unsigned char>(r * 31 + c * 7 + ch);

    Mat roi(parent, 1, 4, 1, 4);
    ASSERT_FALSE(roi.IsContinuous());

    const std::string path = "test_roi_write.png";
    EXPECT_EQ(ImWrite(path, roi, IMAGE_FORMAT_PNG), IMAGE_ERROR_OK);

    Mat loaded = ImRead(path);
    ASSERT_FALSE(loaded.Empty());
    EXPECT_EQ(loaded.Rows(), 3);
    EXPECT_EQ(loaded.Cols(), 3);
    EXPECT_EQ(loaded.Channels(), 3);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            for (int ch = 0; ch < 3; ++ch)
                EXPECT_EQ(loaded.At<unsigned char>(r, c, ch),
                          roi.At<unsigned char>(r, c, ch));

    std::remove(path.c_str());
}

// ---------- Mat(cols, rows, ImgFormat) — YUV/YUVA allocation ----------

TEST(ImageCore, MatYuvConstructAndClone)
{
    const int w = 4, h = 4;
    Mat m(w, h, IMAGE_FORMAT_NV12);
    EXPECT_TRUE(IsYUVFormat(m.Format()));
    EXPECT_EQ(m.Format(), static_cast<int>(IMAGE_FORMAT_NV12));
    EXPECT_EQ(m.Channels(), 2);         // format-derived plane count

    unsigned actual = CalculateImageSize(w, h, IMAGE_FORMAT_NV12);  // w*h*12/8
    EXPECT_EQ(actual, 24u);

    // Allocation must be at least the YUVA baseline (4 B/px) — the extra
    // free memory is by design.
    EXPECT_EQ(m.GetEigenMatrix<unsigned char>().size(),
              static_cast<long long>(w * h * 4));

    for (unsigned i = 0; i < actual; ++i)
        m.Data()[i] = static_cast<unsigned char>(i * 3 + 1);

    Mat c = m.Clone();
    EXPECT_EQ(c.Format(), static_cast<int>(IMAGE_FORMAT_NV12));
    EXPECT_EQ(c.Channels(), 2);
    EXPECT_NE(c.Data(), m.Data());
    EXPECT_EQ(std::memcmp(c.Data(), m.Data(), actual), 0);
}

TEST(ImageCore, MatYuvAllocUpperBound)
{
    // 444P: 3 B/px — the YUVA baseline (4 B/px) leaves extra slack.
    Mat m444(4, 2, IMAGE_FORMAT_444P);
    unsigned need444 = CalculateImageSize(4, 2, IMAGE_FORMAT_444P);   // 24
    EXPECT_EQ(need444, 24u);
    EXPECT_EQ(m444.Channels(), 3);
    EXPECT_EQ(m444.GetEigenMatrix<unsigned char>().size(), static_cast<long long>(4 * 2 * 4));
    for (unsigned i = 0; i < need444; ++i)
        m444.Data()[i] = static_cast<unsigned char>(i);
    Mat c444 = m444.Clone();
    EXPECT_EQ(c444.Format(), static_cast<int>(IMAGE_FORMAT_444P));
    EXPECT_EQ(std::memcmp(c444.Data(), m444.Data(), need444), 0);

    // Y416: 8 B/px — auto-expanded beyond the 4 B/px baseline.
    Mat m416(2, 2, IMAGE_FORMAT_Y416);
    unsigned need416 = CalculateImageSize(2, 2, IMAGE_FORMAT_Y416);   // 32
    EXPECT_EQ(need416, 32u);
    EXPECT_EQ(m416.Channels(), 8);
    EXPECT_EQ(m416.GetEigenMatrix<unsigned char>().size(), static_cast<long long>(2 * 2 * 8));
    for (unsigned i = 0; i < need416; ++i)
        m416.Data()[i] = static_cast<unsigned char>(i * 5 + 3);
    Mat c416 = m416.Clone();
    EXPECT_EQ(c416.Format(), static_cast<int>(IMAGE_FORMAT_Y416));
    EXPECT_EQ(std::memcmp(c416.Data(), m416.Data(), need416), 0);
}

// ---------- External raw/YUV buffers (non-dense formats) ----------

TEST(ImageCore, MatExternalNv12CopiesExactSize)
{
    const int w = 6, h = 4;
    const unsigned actual = CalculateImageSize(w, h, IMAGE_FORMAT_NV12);
    ASSERT_EQ(actual, 36u);

    std::vector<unsigned char> buf(actual);
    fillPattern(buf, 9);

    Mat m(w, h, IMAGE_FORMAT_NV12, buf.data());
    EXPECT_EQ(m.Format(), static_cast<int>(IMAGE_FORMAT_NV12));
    EXPECT_EQ(m.Rows(), h);
    EXPECT_EQ(m.Cols(), w);
    EXPECT_EQ(m.Channels(), 2);
    EXPECT_NE(m.Data(), buf.data());
    EXPECT_EQ(std::memcmp(m.Data(), buf.data(), actual), 0);

    // The source must be copied: mutating it cannot change the Mat.
    buf[0] ^= 0xFF;
    EXPECT_NE(m.Data()[0], buf[0]);

    Mat c = m.Clone();
    EXPECT_EQ(c.Format(), static_cast<int>(IMAGE_FORMAT_NV12));
    EXPECT_NE(c.Data(), m.Data());
    EXPECT_EQ(std::memcmp(c.Data(), m.Data(), actual), 0);
}

TEST(ImageCore, MatExternalI420CopiesExactSize)
{
    const int w = 6, h = 4;
    const unsigned actual = CalculateImageSize(w, h, IMAGE_FORMAT_I420);
    ASSERT_EQ(actual, 36u);

    std::vector<unsigned char> buf(actual);
    fillPattern(buf, 17);

    Mat m(w, h, IMAGE_FORMAT_I420, buf.data());
    EXPECT_EQ(m.Format(), static_cast<int>(IMAGE_FORMAT_I420));
    EXPECT_NE(m.Data(), buf.data());
    EXPECT_EQ(std::memcmp(m.Data(), buf.data(), actual), 0);

    Mat c = m.Clone();
    EXPECT_NE(c.Data(), m.Data());
    EXPECT_EQ(std::memcmp(c.Data(), m.Data(), actual), 0);
}

TEST(ImageCore, MatExternalY16CopiesExactSize)
{
    const int w = 5, h = 3;
    const unsigned actual = CalculateImageSize(w, h, IMAGE_FORMAT_Y16);
    ASSERT_EQ(actual, 30u);     // 5*3*2 bytes

    std::vector<unsigned char> buf(actual);
    fillPattern(buf, 23);

    Mat m(w, h, IMAGE_FORMAT_Y16, buf.data());
    EXPECT_EQ(m.Format(), static_cast<int>(IMAGE_FORMAT_Y16));
    EXPECT_EQ(m.Depth(), CV_16S);
    const unsigned char* mBytes = reinterpret_cast<const unsigned char*>(
        m.GetEigenMatrix<int16_t>().data());
    EXPECT_NE(mBytes, buf.data());
    EXPECT_EQ(std::memcmp(mBytes, buf.data(), actual), 0);

    Mat c = m.Clone();
    const unsigned char* cBytes = reinterpret_cast<const unsigned char*>(
        c.GetEigenMatrix<int16_t>().data());
    EXPECT_NE(cBytes, mBytes);
    EXPECT_EQ(std::memcmp(cBytes, mBytes, actual), 0);
}

// ---------- PPM P4 / P6 round trips ----------

TEST(ImageCore, PpmP4RoundTrip)
{
    const int w = 33, h = 17;           // odd width exercises the row stride
    std::vector<unsigned char> src(w * h);
    for (size_t i = 0; i < src.size(); ++i)
        src[i] = (((i * 13 + 5) & 0xFF) < 128) ? 0 : 255;

    ASSERT_EQ(PpmWrite("test_p4.pbm", w, h, 1, PPMType_FMT_P4, src.data()),
              IMAGE_ERROR_OK);

    int rtype = PPMType_FMT_P4;
    ImageBuffer out;
    ASSERT_EQ(PpmRead("test_p4.pbm", out, rtype), IMAGE_ERROR_OK);
    EXPECT_EQ(out.width, w);
    EXPECT_EQ(out.height, h);
    EXPECT_EQ(out.channels, 1);
    EXPECT_EQ(rtype, static_cast<int>(PPMType_FMT_P4));
    ASSERT_TRUE(out.Valid());
    for (int i = 0; i < w * h; ++i)
        ASSERT_EQ(out.data[i], src[i]) << "pixel " << i;
    remove("test_p4.pbm");
}

TEST(ImageCore, PpmP6RoundTrip)
{
    const int w = 5, h = 4;
    std::vector<unsigned char> src(w * h * 3);
    fillPattern(src, 42);

    ASSERT_EQ(PpmWrite("test_p6.ppm", w, h, 3, PPMType_FMT_P6, src.data()),
              IMAGE_ERROR_OK);

    int rtype = 0;
    ImageBuffer out;
    ASSERT_EQ(PpmRead("test_p6.ppm", out, rtype), IMAGE_ERROR_OK);
    EXPECT_EQ(out.width, w);
    EXPECT_EQ(out.height, h);
    EXPECT_EQ(out.channels, 3);
    EXPECT_EQ(rtype, static_cast<int>(PPMType_FMT_P6));
    ASSERT_TRUE(out.Valid());
    for (size_t i = 0; i < src.size(); ++i)
        ASSERT_EQ(out.data[i], src[i]) << "byte " << i;
    remove("test_p6.ppm");
}

// Regression: writing a PPM from an RGBA buffer used to dump the first 3*N
// bytes of the RGBA data, shifting every row by one byte (visible stripes).
TEST(ImageCore, PpmP6WriteFromRgbaDropsAlpha)
{
    const int w = 4, h = 3;
    std::vector<unsigned char> rgba(static_cast<size_t>(w) * h * 4);
    for (int i = 0; i < w * h; ++i)
    {
        rgba[i * 4 + 0] = static_cast<unsigned char>(i * 7 + 1);
        rgba[i * 4 + 1] = static_cast<unsigned char>(i * 11 + 2);
        rgba[i * 4 + 2] = static_cast<unsigned char>(i * 13 + 3);
        rgba[i * 4 + 3] = 0xEE; // alpha must be ignored
    }

    ASSERT_EQ(PpmWrite("test_p6_rgba.ppm", w, h, 4, PPMType_FMT_P6, rgba.data()),
              IMAGE_ERROR_OK);

    int rtype = 0;
    ImageBuffer out;
    ASSERT_EQ(PpmRead("test_p6_rgba.ppm", out, rtype), IMAGE_ERROR_OK);
    ASSERT_TRUE(out.Valid());
    EXPECT_EQ(out.channels, 3);
    for (int i = 0; i < w * h; ++i)
    {
        EXPECT_EQ(out.data[i * 3 + 0], rgba[i * 4 + 0]) << "pixel " << i;
        EXPECT_EQ(out.data[i * 3 + 1], rgba[i * 4 + 1]) << "pixel " << i;
        EXPECT_EQ(out.data[i * 3 + 2], rgba[i * 4 + 2]) << "pixel " << i;
    }
    remove("test_p6_rgba.ppm");
}

TEST(ImageCore, PpmP6WriteExpandsGray)
{
    const int w = 4, h = 1;
    const unsigned char gray[w] = {0, 64, 128, 255};

    ASSERT_EQ(PpmWrite("test_p6_gray.ppm", w, h, 1, PPMType_FMT_P6, (unsigned char*)gray),
              IMAGE_ERROR_OK);

    int rtype = 0;
    ImageBuffer out;
    ASSERT_EQ(PpmRead("test_p6_gray.ppm", out, rtype), IMAGE_ERROR_OK);
    ASSERT_TRUE(out.Valid());
    EXPECT_EQ(out.channels, 3);
    for (int i = 0; i < w; ++i)
        for (int c = 0; c < 3; ++c)
            EXPECT_EQ(out.data[i * 3 + c], gray[i]) << "pixel " << i << " channel " << c;
    remove("test_p6_gray.ppm");
}

TEST(ImageCore, PpmP5WriteConvertsRgbToGray)
{
    const int w = 4, h = 1;
    const unsigned char rgb[w * 3] = {
        255, 0, 0,
        0, 255, 0,
        0, 0, 255,
        10, 20, 30,
    };
    const unsigned char expected[w] = {76, 149, 28, 18};

    ASSERT_EQ(PpmWrite("test_p5_rgb.pgm", w, h, 3, PPMType_FMT_P5, (unsigned char*)rgb),
              IMAGE_ERROR_OK);

    int rtype = 0;
    ImageBuffer out;
    ASSERT_EQ(PpmRead("test_p5_rgb.pgm", out, rtype), IMAGE_ERROR_OK);
    ASSERT_TRUE(out.Valid());
    EXPECT_EQ(out.channels, 1);
    for (int i = 0; i < w; ++i)
        EXPECT_EQ(out.data[i], expected[i]) << "pixel " << i;
    remove("test_p5_rgb.pgm");
}

// ---------- ImRead dispatch + ownership ----------

TEST(ImageCore, ImReadOwnsBuffer)
{
    // .ppm must be dispatched to PpmRead (previously only .pbm was handled,
    // so ppm/pgm fell through to stb_image which cannot decode PNM).
    const int w = 6, h = 5;
    std::vector<unsigned char> src(w * h * 3);
    fillPattern(src, 7);
    ASSERT_EQ(PpmWrite("test_imread.ppm", w, h, 3, PPMType_FMT_P6, src.data()),
              IMAGE_ERROR_OK);

    Mat a = ImRead("test_imread.ppm");
    ASSERT_FALSE(a.Empty());
    EXPECT_EQ(a.Rows(), h);
    EXPECT_EQ(a.Cols(), w);
    EXPECT_EQ(a.Channels(), 3);
    EXPECT_EQ(a.Format(), static_cast<int>(IMAGE_FORMAT_RGB24));
    EXPECT_EQ(std::memcmp(a.Data(), src.data(), src.size()), 0);

    // A second read must not invalidate the first Mat (ownership regression).
    Mat b = ImRead("test_imread.ppm");
    ASSERT_FALSE(b.Empty());
    EXPECT_EQ(std::memcmp(a.Data(), src.data(), src.size()), 0);
    EXPECT_NE(a.Data(), b.Data());
    remove("test_imread.ppm");
}

TEST(ImageCore, ImReadRawNv12NoOverread)
{
    const int w = 6, h = 4;
    const unsigned actual = CalculateImageSize(w, h, IMAGE_FORMAT_NV12);
    ASSERT_EQ(actual, 36u);

    std::vector<unsigned char> src(actual);
    fillPattern(src, 11);

    {
        std::ofstream out("test_nv12_exact.yuv", std::ios::binary);
        ASSERT_TRUE(out.good());
        out.write(reinterpret_cast<const char*>(src.data()),
            static_cast<std::streamsize>(src.size()));
    }

    Mat m = ImRead("test_nv12_exact.yuv", w, h, IMAGE_FORMAT_NV12);
    ASSERT_FALSE(m.Empty());
    EXPECT_EQ(m.Rows(), h);
    EXPECT_EQ(m.Cols(), w);
    EXPECT_EQ(m.Channels(), 2);
    EXPECT_EQ(m.Format(), static_cast<int>(IMAGE_FORMAT_NV12));
    EXPECT_EQ(std::memcmp(m.Data(), src.data(), src.size()), 0);

    Mat c = m.Clone();
    EXPECT_FALSE(c.Empty());
    EXPECT_NE(c.Data(), m.Data());
    EXPECT_EQ(std::memcmp(c.Data(), m.Data(), src.size()), 0);

    remove("test_nv12_exact.yuv");
}

// ---------- Gray + alpha decode must expand to RGBA (no over-read) ----------

TEST(ImageCore, ImReadGrayAlphaExpandsToRgba)
{
    // A 2-channel PNG (grayscale + alpha) makes stbi_load report comp==2.
    // Before the fix ImRead wrapped it as RGBA (4 B/px) and Clone() read past
    // the 2 B/px source buffer (heap over-read).  It must now expand to RGBA.
    const int w = 6, h = 5;
    std::vector<unsigned char> src(static_cast<size_t>(w) * h * 2);
    for (int r = 0; r < h; ++r)
        for (int c = 0; c < w; ++c)
        {
            unsigned char* px = &src[(static_cast<size_t>(r) * w + c) * 2];
            px[0] = static_cast<unsigned char>(r * 40 + c * 3);              // gray
            px[1] = static_cast<unsigned char>(255 - (r * 20 + c * 5));      // alpha
        }

    ASSERT_EQ(stbi_write_png("test_ga.png", w, h, 2, src.data(), w * 2), 1);

    Mat m = ImRead("test_ga.png");
    ASSERT_FALSE(m.Empty());
    EXPECT_EQ(m.Rows(), h);
    EXPECT_EQ(m.Cols(), w);
    EXPECT_EQ(m.Channels(), 4);
    EXPECT_EQ(m.Format(), static_cast<int>(IMAGE_FORMAT_RGBA));
    for (int r = 0; r < h; ++r)
        for (int c = 0; c < w; ++c)
        {
            const unsigned char g = static_cast<unsigned char>(r * 40 + c * 3);
            const unsigned char a = static_cast<unsigned char>(255 - (r * 20 + c * 5));
            EXPECT_EQ(m.At<unsigned char>(r, c, 0), g) << "R " << r << "," << c;
            EXPECT_EQ(m.At<unsigned char>(r, c, 1), g) << "G " << r << "," << c;
            EXPECT_EQ(m.At<unsigned char>(r, c, 2), g) << "B " << r << "," << c;
            EXPECT_EQ(m.At<unsigned char>(r, c, 3), a) << "A " << r << "," << c;
        }
    remove("test_ga.png");
}

// ---------- TIFF multi-sample interleaved decode ----------

TEST(ImageCore, TiffRgbInterleavedDecode)
{
    const int w = 4, h = 3, ch = 3;
    std::vector<unsigned char> src(w * h * ch);
    fillPattern(src, 99);

    TiffWriteCtx wctx = TiffBeginWrite("test_rgb.tiff", w, h, ch);
    ASSERT_NE(wctx, nullptr);
    ASSERT_EQ(TiffAddPage(wctx, src.data()), IMAGE_ERROR_OK);
    ASSERT_EQ(TiffEndWrite(wctx), IMAGE_ERROR_OK);

    TiffHandle hnd = TiffLoad("test_rgb.tiff");
    ASSERT_NE(hnd, nullptr);
    EXPECT_EQ(TiffGetFrameCount(hnd), 1);
    EXPECT_EQ(TiffGetWidth(hnd), w);
    EXPECT_EQ(TiffGetHeight(hnd), h);
    EXPECT_EQ(TiffGetChannels(hnd), ch);

    ImageBuffer out;
    ASSERT_EQ(TiffDecode(hnd, 0, out), IMAGE_ERROR_OK);
    EXPECT_EQ(out.width, w);
    EXPECT_EQ(out.height, h);
    EXPECT_EQ(out.channels, ch);
    ASSERT_TRUE(out.Valid());
    for (size_t i = 0; i < src.size(); ++i)
        ASSERT_EQ(out.data[i], src[i]) << "byte " << i;
    TiffUnload(hnd);
    remove("test_rgb.tiff");
}

// ---------- XBM round trip (spec LSB-first bit order) ----------

TEST(ImageCore, XbmRoundTrip)
{
    const int w = 20, h = 9;            // w % 8 != 0 exercises the row stride
    std::vector<unsigned char> src(w * h);
    for (size_t i = 0; i < src.size(); ++i)
        src[i] = (((i * 37 + 11) & 0xFF) < 128) ? 0 : 255;

    // Spec sanity: with only the leftmost pixel of row 0 black, the first
    // packed byte must carry bit 0 (LSB), per the XBM spec.
    {
        std::vector<unsigned char> one(w * h, 0);
        one[0] = 255;
        ImageIO::ImageWriter writer("xbm");
        ASSERT_TRUE(writer.Write("test_bit.xbm", one.data(), w, h, 1));
        Mat m = ImRead("test_bit.xbm");
        ASSERT_FALSE(m.Empty());
        EXPECT_EQ(m.Channels(), 1);
        EXPECT_EQ(m.At<unsigned char>(0, 0), 255);   // pixel 0 -> bit 0
        EXPECT_EQ(m.At<unsigned char>(0, 7), 0);     // NOT mirrored to bit 7
        remove("test_bit.xbm");
    }

    ImageIO::ImageWriter writer("xbm");
    ASSERT_TRUE(writer.Write("test.xbm", src.data(), w, h, 1));

    int pw = 0, ph = 0, pch = 0, pfmt = 0;
    unsigned long psz = 0;
    EXPECT_EQ(ImProbe("test.xbm", pw, ph, pch, pfmt, psz), 0);
    EXPECT_EQ(pw, w);
    EXPECT_EQ(ph, h);
    EXPECT_EQ(pfmt, static_cast<int>(IMAGE_FORMAT_XBM));

    Mat m = ImRead("test.xbm");
    ASSERT_FALSE(m.Empty());
    EXPECT_EQ(m.Rows(), h);
    EXPECT_EQ(m.Cols(), w);
    EXPECT_EQ(m.Channels(), 1);
    EXPECT_EQ(m.Format(), static_cast<int>(IMAGE_FORMAT_Y8));
    for (int i = 0; i < w * h; ++i)
        ASSERT_EQ(m.Data()[i], src[i]) << "pixel " << i;
    remove("test.xbm");
}

// ---------- HDR probe + read (Radiance RGBE via stb fallback) ----------

TEST(ImageCore, HdrProbeAndRead)
{
    const int w = 7, h = 5;
    std::vector<float> src(w * h * 3, 0.5f);   // mid-gray, linear

    ASSERT_EQ(stbi_write_hdr("test.hdr", w, h, 3, src.data()), 1);

    int pw = 0, ph = 0, pch = 0, pfmt = 0;
    unsigned long psz = 0;
    // Before the fix kFormatHdr mapped to IMAGE_FORMAT_NONE and probe
    // returned -1, so the app never even attempted to load .hdr files.
    EXPECT_EQ(ImProbe("test.hdr", pw, ph, pch, pfmt, psz), 0);
    EXPECT_EQ(pw, w);
    EXPECT_EQ(ph, h);
    EXPECT_EQ(pfmt, static_cast<int>(IMAGE_FORMAT_HDR));

    Mat m = ImRead("test.hdr");
    ASSERT_FALSE(m.Empty());
    EXPECT_EQ(m.Rows(), h);
    EXPECT_EQ(m.Cols(), w);
    EXPECT_EQ(m.Channels(), 3);

    // 0.5 linear tone-maps to a mid-gray 8-bit value; assert it is neither
    // black nor clipped, without depending on the exact gamma curve.
    long long sum = 0;
    for (int i = 0; i < w * h * 3; ++i)
        sum += m.Data()[i];
    EXPECT_GT(sum, 0);
    EXPECT_LT(sum, static_cast<long long>(w * h * 3) * 255);
    remove("test.hdr");
}

// ---------- TIFF-based RAW probe ----------

TEST(ImageCore, ImProbeNefDetectsRaw)
{
    int pw = 0, ph = 0, pch = 0, pfmt = 0;
    unsigned long psz = 0;
    EXPECT_EQ(ImProbe(sourceImagePath("test_lotus.NEF"),
        pw, ph, pch, pfmt, psz), 0);
    EXPECT_EQ(pfmt, static_cast<int>(IMAGE_FORMAT_RAW));
}

TEST(ImageCore, ImProbeTiffStaysTiff)
{
    int pw = 0, ph = 0, pch = 0, pfmt = 0;
    unsigned long psz = 0;
    EXPECT_EQ(ImProbe(sourceImagePath("test_lake.tiff"),
        pw, ph, pch, pfmt, psz), 0);
    EXPECT_EQ(pfmt, static_cast<int>(IMAGE_FORMAT_TIFF));
}

TEST(ImageCore, ImReadNefDecodes)
{
    if (!IsFormatReadable(IMAGE_FORMAT_RAW))
    {
        RecordProperty("skipped", true);
        return;
    }

    Mat m = ImRead(sourceImagePath("test_lotus.NEF"));
    ASSERT_FALSE(m.Empty());
    // The decoded buffer metadata must match LibRaw's processed bitmap, not
    // imgdata.sizes: dcraw_make_mem_image() swaps width/height for 90/270
    // degree orientations, and reporting the pre-rotation sizes transposes
    // portrait NEF files. test_lotus.NEF is a landscape 6016x4016 frame.
    EXPECT_EQ(m.Cols(), 6016);
    EXPECT_EQ(m.Rows(), 4016);
    EXPECT_EQ(m.Channels(), 3);
    EXPECT_EQ(static_cast<size_t>(m.Step()),
        static_cast<size_t>(m.Cols()) * m.Channels());
}

TEST(ImageCore, ImReadNefPortraitOrientationSwapsDimensions)
{
    Mat m = ImRead(sourceImagePath("RAW_NIKON_D70.NEF"));
    ASSERT_FALSE(m.Empty());
    // RAW_NIKON_D70.NEF stores a 3040x2014 sensor frame with Orientation=8,
    // so LibRaw transposes the processed bitmap (S.flip & 4). The decoded Mat
    // must therefore be portrait. Reading imgdata.sizes (pre-rotation) would
    // produce a landscape 3039x2014 Mat and transpose the texture on upload.
    EXPECT_EQ(m.Cols(), 2014);
    EXPECT_EQ(m.Rows(), 3039);
    EXPECT_EQ(m.Channels(), 3);
    EXPECT_EQ(static_cast<size_t>(m.Step()),
        static_cast<size_t>(m.Cols()) * m.Channels());
}

// ---------- SVG probe + read (nanosvg rasterization) ----------

TEST(ImageCore, SvgProbeAndRead)
{
    const int w = 32, h = 24;
    {
        std::ofstream f("test.svg", std::ios::binary);
        ASSERT_TRUE(f.is_open());
        f << "<?xml version=\"1.0\"?>\n"
          << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << w
          << "\" height=\"" << h << "\" viewBox=\"0 0 " << w << " " << h << "\">"
          << "<rect x=\"8\" y=\"6\" width=\"16\" height=\"12\" fill=\"#FF0000\"/>"
          << "</svg>\n";
    }

    int pw = 0, ph = 0, pch = 0, pfmt = 0;
    unsigned long psz = 0;
    EXPECT_EQ(ImProbe("test.svg", pw, ph, pch, pfmt, psz), 0);
    EXPECT_EQ(pw, w);
    EXPECT_EQ(ph, h);
    EXPECT_EQ(pfmt, static_cast<int>(IMAGE_FORMAT_SVG));

    Mat m = ImRead("test.svg");
    ASSERT_FALSE(m.Empty());
    EXPECT_EQ(m.Rows(), h);
    EXPECT_EQ(m.Cols(), w);
    EXPECT_EQ(m.Channels(), 4);
    EXPECT_EQ(m.Format(), static_cast<int>(IMAGE_FORMAT_RGBA));

    // Center of the red rectangle: solid opaque red.
    EXPECT_EQ(m.At<unsigned char>(12, 16, 0), 255);
    EXPECT_EQ(m.At<unsigned char>(12, 16, 1), 0);
    EXPECT_EQ(m.At<unsigned char>(12, 16, 2), 0);
    EXPECT_EQ(m.At<unsigned char>(12, 16, 3), 255);
    // Corner outside all shapes: fully transparent.
    EXPECT_EQ(m.At<unsigned char>(0, 0, 3), 0);
    remove("test.svg");
}

// ---------- Raw-buffer overloads reject file formats gracefully ----------

TEST(ImageCore, RawOverloadRejectsFileFormats)
{
    // CalculateImageSize() is 0 for file formats (bits == -1 in the format
    // table).  The raw overloads must return an error code instead of
    // asserting: the old assert(requireSize != 0) aborted Debug builds when
    // batch/tools callers passed a probed file format such as XBM.
    unsigned char* raw = nullptr;
    EXPECT_EQ(ImRead("whatever.xbm", 20, 9, IMAGE_FORMAT_XBM, raw),
              IMAGE_ERROR_FORMAT_NOT_SUPPORTED);
    EXPECT_EQ(raw, nullptr);

    Mat m = ImRead("whatever.xbm", 20, 9, IMAGE_FORMAT_XBM);
    EXPECT_TRUE(m.Empty());

    unsigned char dump[16] = {};
    EXPECT_EQ(ImWrite("out.xbm", 4, 4, IMAGE_FORMAT_XBM, dump),
              IMAGE_ERROR_FORMAT_NOT_SUPPORTED);
    EXPECT_EQ(ImWrite("out.bin", 4, 4, IMAGE_FORMAT_NONE, dump),
              IMAGE_ERROR_FORMAT_NOT_SUPPORTED);
    // Raw pixel formats keep working (Y8 4x4 = 16 fixed bytes).
    EXPECT_EQ(ImWrite("out.gray", 4, 4, IMAGE_FORMAT_Y8, dump), IMAGE_ERROR_OK);
    remove("out.gray");
}

// ---------- ImWrite(Mat) guards against an empty Mat ----------

TEST(ImageCore, ImWriteEmptyMatReturnsError)
{
    // ImWrite(path, Mat, format) used to call image.Data() on its first
    // line, which asserts (abort in Debug) when the Mat is empty — e.g.
    // a failed or still-pending async load in the app's convert/save path.
    Mat empty;
    ASSERT_TRUE(empty.Empty());
    EXPECT_EQ(ImWrite("out.png", empty, IMAGE_FORMAT_PNG),
              IMAGE_ERROR_EMPTY_IMAGE);
    EXPECT_EQ(ImWrite("out.png", empty, IMAGE_FORMAT_Y8),
              IMAGE_ERROR_EMPTY_IMAGE);
}
