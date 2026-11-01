#include "test.h"
#include "glformattrans.h"
#include "image.h"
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

INSTANTIATE_TEST_CASE_P(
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

namespace {

std::vector<unsigned char> MakeRedBlueRgb(int width, int height, int channels)
{
    std::vector<unsigned char> pixels(
        static_cast<size_t>(width) * height * channels, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned char* p = pixels.data() +
                (static_cast<size_t>(y) * width + x) * channels;
            if (x < width / 2) {
                p[0] = 255;
            } else {
                p[2] = 255;
            }
            if (channels == 4)
                p[3] = 255;
        }
    }
    return pixels;
}

} // namespace

TEST(GlFormatTrans, SupportsRgbaAndRgb24ToYuv)
{
    const int destinations[] = {
        Format::IMAGE_FORMAT_NV12,
        Format::IMAGE_FORMAT_P010,
        Format::IMAGE_FORMAT_YUY2,
    };
    for (int dst : destinations) {
        EXPECT_TRUE(ImageGL::GlFormatConvertSupported(
            Format::IMAGE_FORMAT_RGBA, dst));
        EXPECT_TRUE(ImageGL::GlFormatConvertSupported(
            Format::IMAGE_FORMAT_RGB24, dst));
        EXPECT_FALSE(ImageGL::GlFormatConvertSupported(
            Format::IMAGE_FORMAT_BGR24, dst));
        EXPECT_FALSE(ImageGL::GlFormatConvertSupported(
            Format::IMAGE_FORMAT_Y8, dst));
    }
}

TEST(GlFormatTrans, RgbaAndRgb24ToNv12)
{
    const int width = 16;
    const int height = 8;
    const auto rgba = MakeRedBlueRgb(width, height, 4);
    const auto rgb24 = MakeRedBlueRgb(width, height, 3);

    const size_t size = ImageGL::GlFormatConvertOutputSize(
        width, height, Format::IMAGE_FORMAT_NV12);
    ASSERT_EQ(static_cast<size_t>(width) * height * 3 / 2, size);

    std::vector<unsigned char> nv12(size, 0);
    ASSERT_EQ(0, ImageGL::GlFormatConvert(
        rgba.data(), Format::IMAGE_FORMAT_RGBA, width, height,
        nv12.data(), Format::IMAGE_FORMAT_NV12))
        << ImageGL::GlFormatLastError();

    EXPECT_NEAR(81, nv12[0], 2);
    EXPECT_NEAR(81, nv12[width / 2 - 1], 2);
    EXPECT_NEAR(41, nv12[width / 2], 2);

    const size_t uvOffset = static_cast<size_t>(width) * height;
    EXPECT_NEAR(90, nv12[uvOffset + 0], 2);
    EXPECT_NEAR(240, nv12[uvOffset + 1], 2);
    EXPECT_NEAR(240, nv12[uvOffset + 8], 2);
    EXPECT_NEAR(110, nv12[uvOffset + 9], 2);

    std::vector<unsigned char> nv12FromRgb24(size, 0);
    ASSERT_EQ(0, ImageGL::GlFormatConvert(
        rgb24.data(), Format::IMAGE_FORMAT_RGB24, width, height,
        nv12FromRgb24.data(), Format::IMAGE_FORMAT_NV12))
        << ImageGL::GlFormatLastError();
    EXPECT_EQ(nv12, nv12FromRgb24);
}

TEST(GlFormatTrans, RgbaToP010)
{
    const int width = 16;
    const int height = 8;
    const auto rgba = MakeRedBlueRgb(width, height, 4);

    const size_t size = ImageGL::GlFormatConvertOutputSize(
        width, height, Format::IMAGE_FORMAT_P010);
    ASSERT_EQ(static_cast<size_t>(width) * height * 3, size);

    std::vector<unsigned char> p010(size, 0);
    ASSERT_EQ(0, ImageGL::GlFormatConvert(
        rgba.data(), Format::IMAGE_FORMAT_RGBA, width, height,
        p010.data(), Format::IMAGE_FORMAT_P010))
        << ImageGL::GlFormatLastError();

    auto word = [&](size_t index) {
        uint16_t value = 0;
        std::memcpy(&value, p010.data() + index * 2, sizeof(value));
        return value;
    };

    EXPECT_NEAR(326, word(0) >> 6, 2);
    EXPECT_NEAR(326, word(width / 2 - 1) >> 6, 2);
    EXPECT_NEAR(164, word(width / 2) >> 6, 2);

    const size_t uvWordOffset = static_cast<size_t>(width) * height;
    EXPECT_NEAR(361, word(uvWordOffset + 0) >> 6, 2);
    EXPECT_NEAR(960, word(uvWordOffset + 1) >> 6, 2);
    EXPECT_NEAR(960, word(uvWordOffset + 8) >> 6, 2);
    EXPECT_NEAR(439, word(uvWordOffset + 9) >> 6, 2);
}

TEST(GlFormatTrans, RgbaToYuy2)
{
    const int width = 16;
    const int height = 8;
    const auto rgba = MakeRedBlueRgb(width, height, 4);

    const size_t size = ImageGL::GlFormatConvertOutputSize(
        width, height, Format::IMAGE_FORMAT_YUY2);
    ASSERT_EQ(static_cast<size_t>(width) * height * 2, size);

    std::vector<unsigned char> yuy2(size, 0);
    ASSERT_EQ(0, ImageGL::GlFormatConvert(
        rgba.data(), Format::IMAGE_FORMAT_RGBA, width, height,
        yuy2.data(), Format::IMAGE_FORMAT_YUY2))
        << ImageGL::GlFormatLastError();

    EXPECT_NEAR(81, yuy2[0], 2);
    EXPECT_NEAR(90, yuy2[1], 2);
    EXPECT_NEAR(81, yuy2[2], 2);
    EXPECT_NEAR(240, yuy2[3], 2);

    EXPECT_NEAR(41, yuy2[16], 2);
    EXPECT_NEAR(240, yuy2[17], 2);
    EXPECT_NEAR(41, yuy2[18], 2);
    EXPECT_NEAR(110, yuy2[19], 2);
}

TEST(GlFormatTrans, YuvRoundTripToRgba)
{
    const int width = 16;
    const int height = 8;
    const auto rgba = MakeRedBlueRgb(width, height, 4);
    const auto decoded = [&](int format, const std::vector<unsigned char>& in) {
        std::vector<unsigned char> out(rgba.size(), 0);
        EXPECT_EQ(0, ImageGL::GlFormatConvert(
            in.data(), format, width, height,
            out.data(), Format::IMAGE_FORMAT_RGBA))
            << ImageGL::GlFormatLastError();
        return out;
    };

    const int formats[] = {
        Format::IMAGE_FORMAT_NV12,
        Format::IMAGE_FORMAT_P010,
        Format::IMAGE_FORMAT_YUY2,
    };
    for (int format : formats) {
        std::vector<unsigned char> encoded(
            ImageGL::GlFormatConvertOutputSize(width, height, format), 0);
        ASSERT_EQ(0, ImageGL::GlFormatConvert(
            rgba.data(), Format::IMAGE_FORMAT_RGBA, width, height,
            encoded.data(), format))
            << ImageGL::GlFormatLastError();

        const auto out = decoded(format, encoded);
        EXPECT_NEAR(255, out[0], 3);
        EXPECT_NEAR(0, out[1], 3);
        EXPECT_NEAR(0, out[2], 3);
        EXPECT_NEAR(255, out[3], 3);

        const size_t blue = (static_cast<size_t>(height - 1) * width +
                             width - 1) * 4;
        EXPECT_NEAR(0, out[blue + 0], 3);
        EXPECT_NEAR(0, out[blue + 1], 3);
        EXPECT_NEAR(255, out[blue + 2], 3);
        EXPECT_NEAR(255, out[blue + 3], 3);
    }
}

TEST(GlFormatTrans, RejectsOddYuvDimensions)
{
    EXPECT_EQ(0u, ImageGL::GlFormatConvertOutputSize(
        15, 8, Format::IMAGE_FORMAT_NV12));
    EXPECT_EQ(0u, ImageGL::GlFormatConvertOutputSize(
        16, 7, Format::IMAGE_FORMAT_NV12));
    EXPECT_EQ(0u, ImageGL::GlFormatConvertOutputSize(
        15, 7, Format::IMAGE_FORMAT_P010));
    EXPECT_EQ(0u, ImageGL::GlFormatConvertOutputSize(
        15, 8, Format::IMAGE_FORMAT_YUY2));
    EXPECT_NE(0u, ImageGL::GlFormatConvertOutputSize(
        16, 7, Format::IMAGE_FORMAT_YUY2));

    std::vector<unsigned char> src(15 * 8 * 4, 0);
    std::vector<unsigned char> dst(15 * 8 * 3 / 2, 0);
    EXPECT_NE(0, ImageGL::GlFormatConvert(
        src.data(), Format::IMAGE_FORMAT_RGBA, 15, 8,
        dst.data(), Format::IMAGE_FORMAT_NV12));
}
