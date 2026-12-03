#include "test.h"
#include "image.h"
#include "imagecolormatrix.h"
#include "imageformat.h"
#include "imagepixel.h"
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
    #include <windows.h>
    #include <sys/stat.h>   // for _mkdir
#else
    #include <sys/stat.h>   // for mkdir
    #include <errno.h>
#endif

/**
 * Check if a directory exists.
 * @param path The directory path.
 * @return true if exists, false otherwise.
 */
inline bool directoryExists(const std::string& path) {
#ifdef _WIN32
    DWORD attrib = GetFileAttributesA(path.c_str());
    return (attrib != INVALID_FILE_ATTRIBUTES && (attrib & FILE_ATTRIBUTE_DIRECTORY));
#else
    struct stat info;
    if (stat(path.c_str(), &info) != 0)
        return false;
    return (info.st_mode & S_IFDIR) != 0;
#endif
}

/**
 * Create a directory (including intermediate directories if needed).
 * For simplicity, this version creates only the final directory;
 * parent directories must already exist.
 * @param path The directory path.
 * @return true on success, false on failure.
 */
inline bool createDirectory(const std::string& path) {
#ifdef _WIN32
    int result = _mkdir(path.c_str());
    // If directory already exists, treat as success
    if (result == 0 || errno == EEXIST)
        return true;
    return false;
#else
    int result = mkdir(path.c_str(), 0755);
    if (result == 0 || errno == EEXIST)
        return true;
    return false;
#endif
}

/**
 * Ensure a directory exists; create it if not.
 * @param path The directory path.
 * @return true if directory exists or was created successfully, false otherwise.
 */
inline bool ensureDirectoryExists(const std::string& path) {
    if (directoryExists(path))
        return true;
    return createDirectory(path);
}

class TestTransferFunc : public TestBase, public ::testing::WithParamInterface<std::tuple<TestTransferParamsBuffer, TestTransferParamsBuffer>> {
public:
    TestTransferFunc():testSrcBuffer(::testing::get<0>(GetParam())),testDstBuffer(::testing::get<1>(GetParam()))
    {
    }
    ~TestTransferFunc(){}
    bool checkTransParams(TestTransferParamsBuffer& buffer)
    {
        if((buffer.file.empty()))
            return  false;
        if((buffer.width==0) ||(buffer.height==0))
            return  false;
        if(buffer.format<=Format::IMAGE_FORMAT_NONE &&buffer.format>=Format::IMAGE_FORMAT_MAX)
            return false;
        return true;
    }
    bool checkInputParams()
    {
        bool ret = false;
        if (checkTransParams(testSrcBuffer) &&
            checkTransParams(testDstBuffer) &&
            testSrcBuffer.format != testDstBuffer.format)
            ret = true;
        return  ret;
    }
    bool CheckParams()
    {
        return  checkInputParams();
    }
    bool checkOutputParams()
    {
        bool ret = true;

        return  ret;
    }
    void SkipTest()
    {
        std::ostringstream oss;
        if(testSrcBuffer.format==testDstBuffer.format)
        {
            oss <<std::endl;
            oss << "src format is same with dst format ,so skipped" << std::endl;
            oss <<std::endl;
        }
        else
        {
            oss <<std::endl;
            oss << "***********params is invalid start**************" << std::endl;
            oss << " src file:" << testSrcBuffer.file << std::endl;
            oss << " src width:" << testSrcBuffer.width << std::endl;
            oss << " src height:" << testSrcBuffer.height << std::endl;
            oss << " src format:" << Format::MapFormatToString(testSrcBuffer.format) << std::endl;
            oss << " dst file::" << testDstBuffer.file << std::endl;
            oss << " dst width:" << testDstBuffer.width << std::endl;
            oss << " dst height:" << testDstBuffer.height << std::endl;
            oss << " dst format:" << Format::MapFormatToString(testDstBuffer.format) << std::endl;
            oss << "***********params is invalid end**************" << std::endl;
            oss <<std::endl;
        }
        TestBase::SkipTest(oss.str());
    }
    bool Execute()
    {
        int width=testSrcBuffer.width;
        int height=testSrcBuffer.height;
        int srcFormat=(Format::ImgFormat)testSrcBuffer.format;
        int dstFormat=(Format::ImgFormat)testDstBuffer.format;

        if (!ensureDirectoryExists(testDstBuffer.file)) {
            std::cerr << "Failed to prepare directory.\n";
            return false;
        }
        std::string output=testDstBuffer.file+"/output_"+Format::MapFormatToString(testSrcBuffer.format)+"_"+Format::MapFormatToString(testDstBuffer.format);
        if(Format::IsYUVFormat(testDstBuffer.format))
            output+=".yuv";
        else
            output += ".rgb";

        unsigned int srcSize = Format::CalculateImageSize(width, height, srcFormat);
        EXPECT_GT(srcSize, 0);
        unsigned char* srcImage = (unsigned char*)malloc(srcSize);
        EXPECT_EQ(0, Image::ImRead(testSrcBuffer.file, width, height, srcFormat, srcImage));

        unsigned int dstSize = Format::CalculateImageSize(width, height, dstFormat);
        EXPECT_GT(dstSize, 0);
        unsigned char* dstImage = (unsigned char*)malloc(dstSize);
        EXPECT_EQ(0, Image::ImConvertFormat(width, height, srcFormat, srcImage, dstFormat, dstImage));
        EXPECT_EQ(0, Image::ImWrite(output, width, height, dstFormat, dstImage));

        free(srcImage);
        free(dstImage);
        return true;
    };

protected:
    TestTransferParamsBuffer testSrcBuffer;
    TestTransferParamsBuffer testDstBuffer;

};

TEST_P(TestTransferFunc, TransferWithOutData)
{
    if (!CheckParams()) {
        SkipTest();
        return;
    }
#if 0
    std::ostringstream oss;
    oss << "params : ";
    oss <<" src file: "<<testSrcBuffer.file;
    oss <<" src width: "<<testSrcBuffer.width;
    oss <<" src height: "<<testSrcBuffer.height;
    oss <<" src format: "<<Format::MapFormatToString(testSrcBuffer.format);
    oss <<" dst file: "<<testDstBuffer.file;
    oss <<" dst width: "<<testDstBuffer.width;
    oss <<" dst height: "<<testDstBuffer.height;
    oss <<" dst format: "<<Format::MapFormatToString(testDstBuffer.format);
    SCOPED_TRACE(oss.str());
#endif
    EXPECT_EQ(true,Execute());
}

INSTANTIATE_TEST_SUITE_P(
    Transfer, TestTransferFunc,
    ::testing::Combine(::testing::ValuesIn(gSrcTransferBuffer),
                ::testing::ValuesIn(gDstTransferBuffer)));
// namespace VAAPI

TEST(Nv12TiledSwizzle, MortonHelpers)
{
    EXPECT_EQ(0u, Format::NextPow2(0));
    EXPECT_EQ(1u, Format::NextPow2(1));
    EXPECT_EQ(4u, Format::NextPow2(3));
    EXPECT_EQ(4u, Format::NextPow2(4));
    EXPECT_EQ(8u, Format::NextPow2(5));
    EXPECT_EQ(2u, Format::MortonEncode2D(0, 1, 2, 2));
    EXPECT_EQ(1u, Format::MortonEncode2D(1, 0, 2, 2));
    EXPECT_EQ(3u, Format::MortonEncode2D(1, 1, 2, 2));
    EXPECT_EQ(4u, Format::MortonEncode2D(2, 0, 2, 2));
}

static void runTiledRoundTrip(unsigned int width, unsigned int height, int format,
                              unsigned int expectedSize)
{
    const unsigned int size = Format::CalculateImageSize(width, height, format);
    ASSERT_EQ(expectedSize, size);
    unsigned char* buffer = (unsigned char*)malloc(size);
    ASSERT_NE(nullptr, buffer);
    memset(buffer, 0, size);
    const unsigned int chromaCols = (width + 1) / 2;
    for (unsigned int y = 0; y < height; y++)
    {
        for (unsigned int x = 0; x < width; x++)
        {
            const unsigned char groupId = (unsigned char)((y / 2) * chromaCols + (x / 2));
            Pixel::PixValue value{groupId, (unsigned char)(groupId ^ 0xA5),
                                    (unsigned char)(groupId ^ 0x5A), 0xff};
            Pixel::PixPos pos{x, y};
            ASSERT_EQ(0, Pixel::SetPixValueByFormat(buffer, width, height, value, pos, format));
        }
    }
    for (unsigned int y = 0; y < height; y++)
    {
        for (unsigned int x = 0; x < width; x++)
        {
            const unsigned char groupId = (unsigned char)((y / 2) * chromaCols + (x / 2));
            Pixel::PixValue value{};
            Pixel::PixPos pos{x, y};
            ASSERT_EQ(0, Pixel::GetPixValueByFormat(buffer, width, height, value, pos, format));
            EXPECT_EQ(groupId, value.x) << "Y mismatch at (" << x << "," << y << ")";
            EXPECT_EQ((unsigned char)(groupId ^ 0xA5), value.y) << "U mismatch at (" << x << "," << y << ")";
            EXPECT_EQ((unsigned char)(groupId ^ 0x5A), value.z) << "V mismatch at (" << x << "," << y << ")";
        }
    }
    free(buffer);
}

TEST(Nv12TiledSwizzle, TwoToOneSeriesNonPow2Grid)
{
    runTiledRoundTrip(48, 16, Format::IMAGE_FORMAT_NV12_TILED16x8, 1536);
    EXPECT_EQ(0u, Format::CalculateImageSize(50, 16, Format::IMAGE_FORMAT_NV12_TILED16x8));
}

TEST(Nv12TiledSwizzle, SquarePaddedSeriesPartialBlocks)
{
    runTiledRoundTrip(10, 10, Format::IMAGE_FORMAT_NV12_TILED4x4, 384);
}

TEST(Nv12TiledSwizzle, SeparateYAndUVPlanes)
{
    // 8x8 with 4x4 tiles -> 2x2 tile grid, Y plane = 4*16 = 64 bytes,
    // UV plane = 32 bytes, total 96.
    const unsigned int width = 8;
    const unsigned int height = 8;
    const int format = Format::IMAGE_FORMAT_NV12_TILED4x4;
    const unsigned int size = Format::CalculateImageSize(width, height, format);
    ASSERT_EQ(96u, size);
    unsigned char* buffer = (unsigned char*)malloc(size);
    ASSERT_NE(nullptr, buffer);
    memset(buffer, 0, size);

    // Tile (0,0) pixel (0,0): Y at 0, UV pair at start of UV plane (64).
    Pixel::PixValue v00{0x10, 0x20, 0x30, 0xff};
    Pixel::PixPos p00{0, 0};
    ASSERT_EQ(0, Pixel::SetPixValueByFormat(buffer, width, height, v00, p00, format));
    EXPECT_EQ(0x10, buffer[0]);
    EXPECT_EQ(0x20, buffer[64]);
    EXPECT_EQ(0x30, buffer[65]);

    // Tile (1,0) pixel (4,0): Y tile offset = morton(1,0)*16 = 16 (not 24
    // as in the old interleaved-block layout); UV at 64 + morton(1,0)*8 = 72.
    Pixel::PixValue v10{0x11, 0x21, 0x31, 0xff};
    Pixel::PixPos p10{4, 0};
    ASSERT_EQ(0, Pixel::SetPixValueByFormat(buffer, width, height, v10, p10, format));
    EXPECT_EQ(0x11, buffer[16]);
    EXPECT_EQ(0x21, buffer[72]);
    EXPECT_EQ(0x31, buffer[73]);

    // No chroma bytes may appear inside the Y plane.
    for (unsigned int i = 0; i < 64; i++)
    {
        EXPECT_NE(0x20, buffer[i]);
        EXPECT_NE(0x30, buffer[i]);
        EXPECT_NE(0x21, buffer[i]);
        EXPECT_NE(0x31, buffer[i]);
    }

    free(buffer);
}


TEST(Nv21PixelOrder, GetReadsVThenU)
{
    const unsigned int width = 4;
    const unsigned int height = 4;
    const unsigned int size = Format::CalculateImageSize(
        width, height, Format::IMAGE_FORMAT_NV21);
    std::vector<unsigned char> buffer(size, 0);

    Pixel::PixValue input{10, 20, 30, 0xff};
    Pixel::PixPos pos{0, 0};
    ASSERT_EQ(0, Pixel::SetPixValueByFormat(
        buffer.data(), width, height, input, pos, Format::IMAGE_FORMAT_NV21));

    EXPECT_EQ(10, buffer[0]);
    EXPECT_EQ(30, buffer[width * height]);
    EXPECT_EQ(20, buffer[width * height + 1]);

    Pixel::PixValue output{};
    ASSERT_EQ(0, Pixel::GetPixValueByFormat(
        buffer.data(), width, height, output, pos, Format::IMAGE_FORMAT_NV21));
    EXPECT_EQ(10, output.x);
    EXPECT_EQ(20, output.y);
    EXPECT_EQ(30, output.z);
}

TEST(Nv21PixelOrder, RgbaMatchesNv12WithSwappedChroma)
{
    const unsigned int width = 4;
    const unsigned int height = 4;
    const unsigned int yuvSize = Format::CalculateImageSize(
        width, height, Format::IMAGE_FORMAT_NV12);
    const unsigned int rgbaSize = Format::CalculateImageSize(
        width, height, Format::IMAGE_FORMAT_RGBA);

    std::vector<unsigned char> nv12(yuvSize, 0);
    std::vector<unsigned char> nv21(yuvSize, 0);
    for (unsigned int i = 0; i < width * height; i++)
    {
        nv12[i] = nv21[i] = 81;
    }
    for (unsigned int i = 0; i < width * height / 2; i += 2)
    {
        nv12[width * height + i] = 90;
        nv12[width * height + i + 1] = 240;
        nv21[width * height + i] = 240;
        nv21[width * height + i + 1] = 90;
    }

    std::vector<unsigned char> rgba12(rgbaSize, 0);
    std::vector<unsigned char> rgba21(rgbaSize, 0);
    ASSERT_EQ(0, Image::ImConvertFormat(width, height,
        Format::IMAGE_FORMAT_NV12, nv12.data(),
        Format::IMAGE_FORMAT_RGBA, rgba12.data()));
    ASSERT_EQ(0, Image::ImConvertFormat(width, height,
        Format::IMAGE_FORMAT_NV21, nv21.data(),
        Format::IMAGE_FORMAT_RGBA, rgba21.data()));

    EXPECT_TRUE(rgba12 == rgba21);

    std::vector<unsigned char> wrong(rgbaSize, 0);
    ASSERT_EQ(0, Image::ImConvertFormat(width, height,
        Format::IMAGE_FORMAT_NV12, nv21.data(),
        Format::IMAGE_FORMAT_RGBA, wrong.data()));
    EXPECT_FALSE(rgba12 == wrong);
}

// ============================================================================
// YUV <-> RGB color matrix suites (see imagecolormatrix.h).
//
// The matrix is resolved once per process from IMAGE_YUV_COLOR_MATRIX (or
// imageConfig.txt; default BT.601), so each suite below runs in its own CTest
// process with a dedicated ENVIRONMENT property (UnitTest/CMakeLists.txt).
// Every suite skips itself when the resolved matrix does not match, so the
// unfiltered ImageViewTest run keeps exercising the BT.601 default.
// ============================================================================

namespace {

// Suites whose matrix is not selected in this process just report and return
// (they run fully in their dedicated CTest process, see UnitTest/CMakeLists.txt).
bool YuvMatrixMatches(int expected)
{
    if (GetYuvColorMatrix() != expected) {
        std::cout << "[  SKIPPED ] resolved color matrix does not match this suite\n";
        return false;
    }
    return true;
}

std::vector<unsigned char> MakeUniformRgb(int w, int h, int channels,
                                          unsigned char r, unsigned char g,
                                          unsigned char b)
{
    std::vector<unsigned char> pixels(static_cast<size_t>(w) * h * channels, 0);
    for (size_t i = 0; i < pixels.size(); i += channels) {
        pixels[i + 0] = r;
        pixels[i + 1] = g;
        pixels[i + 2] = b;
        if (channels == 4)
            pixels[i + 3] = 255;
    }
    return pixels;
}

struct RgbToYuvCase { unsigned char r, g, b, y, cb, cr; };

void RunRgbToNv12KnownValues(const RgbToYuvCase* cases, size_t count)
{
    const unsigned int w = 4, h = 4;
    const size_t yuvSize = Format::CalculateImageSize(
        w, h, Format::IMAGE_FORMAT_NV12);
    const size_t chromaOffset = static_cast<size_t>(w) * h;
    for (size_t i = 0; i < count; i++) {
        const RgbToYuvCase& c = cases[i];
        auto rgb = MakeUniformRgb(w, h, 3, c.r, c.g, c.b);
        std::vector<unsigned char> nv12(yuvSize, 0);
        ASSERT_EQ(0, Image::ImConvertFormat(
            w, h, Format::IMAGE_FORMAT_RGB24, rgb.data(),
            Format::IMAGE_FORMAT_NV12, nv12.data()));
        EXPECT_NEAR(c.y, nv12[0], 2) << "case " << i << " Y";
        EXPECT_NEAR(c.cb, nv12[chromaOffset], 2) << "case " << i << " Cb";
        EXPECT_NEAR(c.cr, nv12[chromaOffset + 1], 2) << "case " << i << " Cr";
    }
}

void RunRgbNv12RgbRoundTrip(void)
{
    const unsigned int w = 4, h = 4;
    const size_t yuvSize = Format::CalculateImageSize(
        w, h, Format::IMAGE_FORMAT_NV12);
    const size_t rgbSize = static_cast<size_t>(w) * h * 3;
    const unsigned char colors[][3] = {
        {255, 0, 0}, {0, 255, 0}, {0, 0, 255},
        {255, 255, 255}, {0, 0, 0},
    };
    for (const auto& color : colors) {
        auto rgb = MakeUniformRgb(w, h, 3, color[0], color[1], color[2]);
        std::vector<unsigned char> nv12(yuvSize, 0);
        ASSERT_EQ(0, Image::ImConvertFormat(
            w, h, Format::IMAGE_FORMAT_RGB24, rgb.data(),
            Format::IMAGE_FORMAT_NV12, nv12.data()));
        std::vector<unsigned char> back(rgbSize, 0);
        ASSERT_EQ(0, Image::ImConvertFormat(
            w, h, Format::IMAGE_FORMAT_NV12, nv12.data(),
            Format::IMAGE_FORMAT_RGB24, back.data()));
        // 5 covers the double quantization of encode+decode (per-channel
        // integer tables then 8-bit chroma sharing), e.g. white decodes G=251
        EXPECT_NEAR(color[0], back[0], 5) << "R";
        EXPECT_NEAR(color[1], back[1], 5) << "G";
        EXPECT_NEAR(color[2], back[2], 5) << "B";
    }
}

} // namespace

TEST(YuvMatrixFallback, DefaultResolvesToBt601)
{
    // Runs in the unfiltered ImageViewTest process (no env var, no config
    // file): the legacy BT.601 values must stay untouched.
    if (!YuvMatrixMatches(YUV_MATRIX_BT601))
        return;
    const RgbToYuvCase cases[] = {
        {255, 0, 0, 81, 90, 240},    // red: legacy regression values
        {255, 255, 255, 233, 128, 129},
        {0, 0, 0, 16, 128, 128},
    };
    RunRgbToNv12KnownValues(cases, sizeof(cases) / sizeof(cases[0]));
}

TEST(YuvMatrixBt601, RgbToYuvKnownValues)
{
    if (!YuvMatrixMatches(YUV_MATRIX_BT601))
        return;
    // values as produced by the per-channel quantized integer tables
    const RgbToYuvCase cases[] = {
        {255, 0, 0, 81, 90, 240},
        {0, 255, 0, 144, 54, 35},
        {0, 0, 255, 40, 240, 110},
        {255, 255, 255, 233, 128, 129},
        {0, 0, 0, 16, 128, 128},
    };
    RunRgbToNv12KnownValues(cases, sizeof(cases) / sizeof(cases[0]));
}

TEST(YuvMatrixBt601, RoundTripPrimaries)
{
    if (!YuvMatrixMatches(YUV_MATRIX_BT601))
        return;
    RunRgbNv12RgbRoundTrip();
}

TEST(YuvMatrixBt709, RgbToYuvKnownValues)
{
    if (!YuvMatrixMatches(YUV_MATRIX_BT709))
        return;
    const RgbToYuvCase cases[] = {
        {255, 0, 0, 62, 102, 240},
        {0, 255, 0, 172, 42, 27},
        {0, 0, 255, 31, 240, 118},
        {255, 255, 255, 233, 128, 129},
        {0, 0, 0, 16, 128, 128},
    };
    RunRgbToNv12KnownValues(cases, sizeof(cases) / sizeof(cases[0]));
}

TEST(YuvMatrixBt709, RoundTripPrimaries)
{
    if (!YuvMatrixMatches(YUV_MATRIX_BT709))
        return;
    RunRgbNv12RgbRoundTrip();
}

TEST(YuvMatrixBt2020, RgbToYuvKnownValues)
{
    if (!YuvMatrixMatches(YUV_MATRIX_BT2020))
        return;
    const RgbToYuvCase cases[] = {
        {255, 0, 0, 73, 96, 240},
        {0, 255, 0, 164, 48, 25},
        {0, 0, 255, 28, 240, 120},
        {255, 255, 255, 233, 128, 129},
        {0, 0, 0, 16, 128, 128},
    };
    RunRgbToNv12KnownValues(cases, sizeof(cases) / sizeof(cases[0]));
}

TEST(YuvMatrixBt2020, RoundTripPrimaries)
{
    if (!YuvMatrixMatches(YUV_MATRIX_BT2020))
        return;
    RunRgbNv12RgbRoundTrip();
}


