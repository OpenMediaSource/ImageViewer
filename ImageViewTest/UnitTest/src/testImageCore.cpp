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

using namespace NsImage;
using namespace NsFormat;

// ============================================================================
// Regression tests for the P0 fixes:
//   - Mat::clone() (format/depth/ROI preservation, YUV flat-copy)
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

// ---------- Mat::clone() ----------

TEST(ImageCore, MatCloneInterleaved8U)
{
    Mat src(5, 3, 3, CV_8U);            // cols=5, rows=3, 3 channels
    for (int r = 0; r < src.rows(); ++r)
        for (int c = 0; c < src.cols(); ++c)
            for (int ch = 0; ch < src.channels(); ++ch)
                src.at<unsigned char>(r, c, ch) =
                    static_cast<unsigned char>(r * 31 + c * 7 + ch);

    Mat dst = src.clone();
    ASSERT_FALSE(dst.empty());
    EXPECT_EQ(dst.rows(), 3);
    EXPECT_EQ(dst.cols(), 5);
    EXPECT_EQ(dst.channels(), 3);
    EXPECT_EQ(dst.depth(), CV_8U);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 5; ++c)
            for (int ch = 0; ch < 3; ++ch)
                ASSERT_EQ(dst.at<unsigned char>(r, c, ch),
                          src.at<unsigned char>(r, c, ch))
                    << "at " << r << "," << c << "," << ch;
}

TEST(ImageCore, MatClonePreservesFormat)
{
    std::vector<unsigned char> buf(4 * 3 * 3);
    fillPattern(buf, 1);

    Mat view(4, 3, IMAGE_FORMAT_RGB24, buf.data());   // non-owning wrap
    ASSERT_TRUE(view.format() == IMAGE_FORMAT_RGB24);

    Mat own = view.clone();                            // owning deep copy
    EXPECT_EQ(own.format(), static_cast<int>(IMAGE_FORMAT_RGB24));
    EXPECT_EQ(own.rows(), 3);
    EXPECT_EQ(own.cols(), 4);
    EXPECT_EQ(own.channels(), 3);
    EXPECT_NE(own.data(), buf.data());
    EXPECT_EQ(std::memcmp(own.data(), buf.data(), buf.size()), 0);
}

TEST(ImageCore, MatClonePreservesDepth)
{
    Mat src(3, 2, 1, CV_32F);
    for (int r = 0; r < src.rows(); ++r)
        for (int c = 0; c < src.cols(); ++c)
            src.at<float>(r, c) = r * 10.0f + c;

    Mat dst = src.clone();
    EXPECT_EQ(dst.depth(), CV_32F);
    EXPECT_EQ(dst.rows(), 2);
    EXPECT_EQ(dst.cols(), 3);
    EXPECT_EQ(dst.channels(), 1);
    EXPECT_FLOAT_EQ(dst.at<float>(1, 2), 12.0f);
}

TEST(ImageCore, MatRoiClone)
{
    Mat parent(4, 4, 1, CV_8U);
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            parent.at<unsigned char>(r, c) = static_cast<unsigned char>(r * 4 + c);

    Mat roi(parent, 1, 3, 1, 3);        // rows 1..2, cols 1..2
    EXPECT_EQ(roi.depth(), CV_8U);      // was indeterminate before the fix
    EXPECT_EQ(roi.format(), parent.format());
    EXPECT_EQ(roi.rows(), 2);
    EXPECT_EQ(roi.cols(), 2);
    EXPECT_EQ(roi.at<unsigned char>(0, 0), 5);    // parent(1,1)
    EXPECT_EQ(roi.at<unsigned char>(1, 1), 10);   // parent(2,2)

    Mat copy = roi.clone();
    EXPECT_EQ(copy.depth(), CV_8U);
    EXPECT_EQ(copy.rows(), 2);
    EXPECT_EQ(copy.cols(), 2);
    EXPECT_EQ(copy.at<unsigned char>(0, 0), 5);
    EXPECT_EQ(copy.at<unsigned char>(1, 1), 10);
}

// ---------- Mat(cols, rows, ImgFormat) — YUV/YUVA allocation ----------

TEST(ImageCore, MatYuvConstructAndClone)
{
    const int w = 4, h = 4;
    Mat m(w, h, IMAGE_FORMAT_NV12);
    EXPECT_TRUE(isYUVFormat(m.format()));
    EXPECT_EQ(m.format(), static_cast<int>(IMAGE_FORMAT_NV12));
    EXPECT_EQ(m.channels(), 2);         // format-derived plane count

    unsigned actual = caculateImageSize(w, h, IMAGE_FORMAT_NV12);  // w*h*12/8
    EXPECT_EQ(actual, 24u);

    // Allocation must be at least the YUVA baseline (4 B/px) — the extra
    // free memory is by design.
    EXPECT_EQ(m.getEigenMatrix<unsigned char>().size(),
              static_cast<long long>(w * h * 4));

    for (unsigned i = 0; i < actual; ++i)
        m.data()[i] = static_cast<unsigned char>(i * 3 + 1);

    Mat c = m.clone();
    EXPECT_EQ(c.format(), static_cast<int>(IMAGE_FORMAT_NV12));
    EXPECT_EQ(c.channels(), 2);
    EXPECT_NE(c.data(), m.data());
    EXPECT_EQ(std::memcmp(c.data(), m.data(), actual), 0);
}

TEST(ImageCore, MatYuvAllocUpperBound)
{
    // 444P: 3 B/px — the YUVA baseline (4 B/px) leaves extra slack.
    Mat m444(4, 2, IMAGE_FORMAT_444P);
    unsigned need444 = caculateImageSize(4, 2, IMAGE_FORMAT_444P);   // 24
    EXPECT_EQ(need444, 24u);
    EXPECT_EQ(m444.channels(), 3);
    EXPECT_EQ(m444.getEigenMatrix<unsigned char>().size(), static_cast<long long>(4 * 2 * 4));
    for (unsigned i = 0; i < need444; ++i)
        m444.data()[i] = static_cast<unsigned char>(i);
    Mat c444 = m444.clone();
    EXPECT_EQ(c444.format(), static_cast<int>(IMAGE_FORMAT_444P));
    EXPECT_EQ(std::memcmp(c444.data(), m444.data(), need444), 0);

    // Y416: 8 B/px — auto-expanded beyond the 4 B/px baseline.
    Mat m416(2, 2, IMAGE_FORMAT_Y416);
    unsigned need416 = caculateImageSize(2, 2, IMAGE_FORMAT_Y416);   // 32
    EXPECT_EQ(need416, 32u);
    EXPECT_EQ(m416.channels(), 8);
    EXPECT_EQ(m416.getEigenMatrix<unsigned char>().size(), static_cast<long long>(2 * 2 * 8));
    for (unsigned i = 0; i < need416; ++i)
        m416.data()[i] = static_cast<unsigned char>(i * 5 + 3);
    Mat c416 = m416.clone();
    EXPECT_EQ(c416.format(), static_cast<int>(IMAGE_FORMAT_Y416));
    EXPECT_EQ(std::memcmp(c416.data(), m416.data(), need416), 0);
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

    int rw = 0, rh = 0, rch = 0, rtype = PPMType_FMT_P4;
    unsigned char* out = nullptr;
    ASSERT_EQ(PpmRead("test_p4.pbm", rw, rh, rch, rtype, out), IMAGE_ERROR_OK);
    EXPECT_EQ(rw, w);
    EXPECT_EQ(rh, h);
    EXPECT_EQ(rch, 1);
    EXPECT_EQ(rtype, static_cast<int>(PPMType_FMT_P4));
    ASSERT_NE(out, nullptr);
    for (int i = 0; i < w * h; ++i)
        ASSERT_EQ(out[i], src[i]) << "pixel " << i;
    // Buffer is owned by PpmRead's holder (valid until the next PpmRead) —
    // do NOT free it here.
    remove("test_p4.pbm");
}

TEST(ImageCore, PpmP6RoundTrip)
{
    const int w = 5, h = 4;
    std::vector<unsigned char> src(w * h * 3);
    fillPattern(src, 42);

    ASSERT_EQ(PpmWrite("test_p6.ppm", w, h, 3, PPMType_FMT_P6, src.data()),
              IMAGE_ERROR_OK);

    int rw = 0, rh = 0, rch = 0, rtype = 0;
    unsigned char* out = nullptr;
    ASSERT_EQ(PpmRead("test_p6.ppm", rw, rh, rch, rtype, out), IMAGE_ERROR_OK);
    EXPECT_EQ(rw, w);
    EXPECT_EQ(rh, h);
    EXPECT_EQ(rch, 3);
    EXPECT_EQ(rtype, static_cast<int>(PPMType_FMT_P6));
    ASSERT_NE(out, nullptr);
    for (size_t i = 0; i < src.size(); ++i)
        ASSERT_EQ(out[i], src[i]) << "byte " << i;
    remove("test_p6.ppm");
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
    ASSERT_FALSE(a.empty());
    EXPECT_EQ(a.rows(), h);
    EXPECT_EQ(a.cols(), w);
    EXPECT_EQ(a.channels(), 3);
    EXPECT_EQ(a.format(), static_cast<int>(IMAGE_FORMAT_RGB24));
    EXPECT_EQ(std::memcmp(a.data(), src.data(), src.size()), 0);

    // A second read must not invalidate the first Mat (ownership regression).
    Mat b = ImRead("test_imread.ppm");
    ASSERT_FALSE(b.empty());
    EXPECT_EQ(std::memcmp(a.data(), src.data(), src.size()), 0);
    EXPECT_NE(a.data(), b.data());
    remove("test_imread.ppm");
}

// ---------- Gray + alpha decode must expand to RGBA (no over-read) ----------

TEST(ImageCore, ImReadGrayAlphaExpandsToRgba)
{
    // A 2-channel PNG (grayscale + alpha) makes stbi_load report comp==2.
    // Before the fix ImRead wrapped it as RGBA (4 B/px) and clone() read past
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
    ASSERT_FALSE(m.empty());
    EXPECT_EQ(m.rows(), h);
    EXPECT_EQ(m.cols(), w);
    EXPECT_EQ(m.channels(), 4);
    EXPECT_EQ(m.format(), static_cast<int>(IMAGE_FORMAT_RGBA));
    for (int r = 0; r < h; ++r)
        for (int c = 0; c < w; ++c)
        {
            const unsigned char g = static_cast<unsigned char>(r * 40 + c * 3);
            const unsigned char a = static_cast<unsigned char>(255 - (r * 20 + c * 5));
            EXPECT_EQ(m.at<unsigned char>(r, c, 0), g) << "R " << r << "," << c;
            EXPECT_EQ(m.at<unsigned char>(r, c, 1), g) << "G " << r << "," << c;
            EXPECT_EQ(m.at<unsigned char>(r, c, 2), g) << "B " << r << "," << c;
            EXPECT_EQ(m.at<unsigned char>(r, c, 3), a) << "A " << r << "," << c;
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

    unsigned char* out = nullptr;
    int dw = 0, dh = 0, dch = 0;
    ASSERT_EQ(TiffDecode(hnd, 0, out, dw, dh, dch), IMAGE_ERROR_OK);
    EXPECT_EQ(dw, w);
    EXPECT_EQ(dh, h);
    EXPECT_EQ(dch, ch);
    ASSERT_NE(out, nullptr);
    for (size_t i = 0; i < src.size(); ++i)
        ASSERT_EQ(out[i], src[i]) << "byte " << i;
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
        NsImageIO::ImageWriter writer("xbm");
        ASSERT_TRUE(writer.write("test_bit.xbm", one.data(), w, h, 1));
        Mat m = ImRead("test_bit.xbm");
        ASSERT_FALSE(m.empty());
        EXPECT_EQ(m.channels(), 1);
        EXPECT_EQ(m.at<unsigned char>(0, 0), 255);   // pixel 0 -> bit 0
        EXPECT_EQ(m.at<unsigned char>(0, 7), 0);     // NOT mirrored to bit 7
        remove("test_bit.xbm");
    }

    NsImageIO::ImageWriter writer("xbm");
    ASSERT_TRUE(writer.write("test.xbm", src.data(), w, h, 1));

    int pw = 0, ph = 0, pch = 0, pfmt = 0;
    unsigned long psz = 0;
    EXPECT_EQ(ImProbe("test.xbm", pw, ph, pch, pfmt, psz), 0);
    EXPECT_EQ(pw, w);
    EXPECT_EQ(ph, h);
    EXPECT_EQ(pfmt, static_cast<int>(IMAGE_FORMAT_XBM));

    Mat m = ImRead("test.xbm");
    ASSERT_FALSE(m.empty());
    EXPECT_EQ(m.rows(), h);
    EXPECT_EQ(m.cols(), w);
    EXPECT_EQ(m.channels(), 1);
    EXPECT_EQ(m.format(), static_cast<int>(IMAGE_FORMAT_Y8));
    for (int i = 0; i < w * h; ++i)
        ASSERT_EQ(m.data()[i], src[i]) << "pixel " << i;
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
    ASSERT_FALSE(m.empty());
    EXPECT_EQ(m.rows(), h);
    EXPECT_EQ(m.cols(), w);
    EXPECT_EQ(m.channels(), 3);

    // 0.5 linear tone-maps to a mid-gray 8-bit value; assert it is neither
    // black nor clipped, without depending on the exact gamma curve.
    long long sum = 0;
    for (int i = 0; i < w * h * 3; ++i)
        sum += m.data()[i];
    EXPECT_GT(sum, 0);
    EXPECT_LT(sum, static_cast<long long>(w * h * 3) * 255);
    remove("test.hdr");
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
    ASSERT_FALSE(m.empty());
    EXPECT_EQ(m.rows(), h);
    EXPECT_EQ(m.cols(), w);
    EXPECT_EQ(m.channels(), 4);
    EXPECT_EQ(m.format(), static_cast<int>(IMAGE_FORMAT_RGBA));

    // Center of the red rectangle: solid opaque red.
    EXPECT_EQ(m.at<unsigned char>(12, 16, 0), 255);
    EXPECT_EQ(m.at<unsigned char>(12, 16, 1), 0);
    EXPECT_EQ(m.at<unsigned char>(12, 16, 2), 0);
    EXPECT_EQ(m.at<unsigned char>(12, 16, 3), 255);
    // Corner outside all shapes: fully transparent.
    EXPECT_EQ(m.at<unsigned char>(0, 0, 3), 0);
    remove("test.svg");
}

// ---------- Raw-buffer overloads reject file formats gracefully ----------

TEST(ImageCore, RawOverloadRejectsFileFormats)
{
    // caculateImageSize() is 0 for file formats (bits == -1 in the format
    // table).  The raw overloads must return an error code instead of
    // asserting: the old assert(requireSize != 0) aborted Debug builds when
    // batch/tools callers passed a probed file format such as XBM.
    unsigned char* raw = nullptr;
    EXPECT_EQ(ImRead("whatever.xbm", 20, 9, IMAGE_FORMAT_XBM, raw),
              IMAGE_ERROR_FORMAT_NOT_SUPPORTED);
    EXPECT_EQ(raw, nullptr);

    Mat m = ImRead("whatever.xbm", 20, 9, IMAGE_FORMAT_XBM);
    EXPECT_TRUE(m.empty());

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
    // ImWrite(path, Mat, format) used to call image.data() on its first
    // line, which asserts (abort in Debug) when the Mat is empty — e.g.
    // a failed or still-pending async load in the app's convert/save path.
    Mat empty;
    ASSERT_TRUE(empty.empty());
    EXPECT_EQ(ImWrite("out.png", empty, IMAGE_FORMAT_PNG),
              IMAGE_ERROR_EMPTY_IMAGE);
    EXPECT_EQ(ImWrite("out.png", empty, IMAGE_FORMAT_Y8),
              IMAGE_ERROR_EMPTY_IMAGE);
}
