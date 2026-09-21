#include "test.h"
#include "image.h"
#include "imageformat.h"
#include "imagepixel.h"
#include <filesystem>
#include <iostream>
#include <iostream>
#include <string>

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
        if(buffer.format<=NsFormat::IMAGE_FORMAT_NONE &&buffer.format>=NsFormat::IMAGE_FORMAT_MAX)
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
    bool checkParams()
    {
        return  checkInputParams();
    }
    bool checkOutputParams()
    {
        bool ret = true;

        return  ret;
    }
    void skipTest()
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
            oss << " src format:" << NsFormat::mapFormatToString(testSrcBuffer.format) << std::endl;
            oss << " dst file::" << testDstBuffer.file << std::endl;
            oss << " dst width:" << testDstBuffer.width << std::endl;
            oss << " dst height:" << testDstBuffer.height << std::endl;
            oss << " dst format:" << NsFormat::mapFormatToString(testDstBuffer.format) << std::endl;
            oss << "***********params is invalid end**************" << std::endl;
            oss <<std::endl;
        }
        TestBase::skipTest(oss.str());
    }
    bool excute()
    {
        int width=testSrcBuffer.width;
        int height=testSrcBuffer.height;
        int srcFormat=(NsFormat::ImgFormat)testSrcBuffer.format;
        int dstFormat=(NsFormat::ImgFormat)testDstBuffer.format;

        if (!ensureDirectoryExists(testDstBuffer.file)) {
            std::cerr << "Failed to prepare directory.\n";
            return false;
        }
        std::string output=testDstBuffer.file+"/output_"+NsFormat::mapFormatToString(testSrcBuffer.format)+"_"+NsFormat::mapFormatToString(testDstBuffer.format);
        if(NsFormat::isYUVFormat(testDstBuffer.format))
            output+=".yuv";
        else
            output += ".rgb";

        unsigned int srcSize = NsFormat::caculateImageSize(width, height, srcFormat);
        EXPECT_GT(srcSize, 0);
        unsigned char* srcImage = (unsigned char*)malloc(srcSize);
        EXPECT_EQ(0, NsImage::ImRead(testSrcBuffer.file, width, height, srcFormat, srcImage));

        unsigned int dstSize = NsFormat::caculateImageSize(width, height, dstFormat);
        EXPECT_GT(dstSize, 0);
        unsigned char* dstImage = (unsigned char*)malloc(dstSize);
        EXPECT_EQ(0, NsImage::ImConvert(width, height, srcFormat, srcImage, dstFormat, dstImage));
        EXPECT_EQ(0, NsImage::ImWrite(output, width, height, dstFormat, dstImage));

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
    if (not checkParams()) {
        skipTest();
        return;
    }
#if 0
    std::ostringstream oss;
    oss << "params : ";
    oss <<" src file: "<<testSrcBuffer.file;
    oss <<" src width: "<<testSrcBuffer.width;
    oss <<" src height: "<<testSrcBuffer.height;
    oss <<" src format: "<<NsFormat::mapFormatToString(testSrcBuffer.format);
    oss <<" dst file: "<<testDstBuffer.file;
    oss <<" dst width: "<<testDstBuffer.width;
    oss <<" dst height: "<<testDstBuffer.height;
    oss <<" dst format: "<<NsFormat::mapFormatToString(testDstBuffer.format);
    SCOPED_TRACE(oss.str());
#endif
    EXPECT_EQ(true,excute());
}

INSTANTIATE_TEST_CASE_P(
    Transfer, TestTransferFunc,
    ::testing::Combine(::testing::ValuesIn(gSrcTransferBuffer),
                ::testing::ValuesIn(gDstTransferBuffer)));
// namespace VAAPI

TEST(Nv12TiledSwizzle, MortonHelpers)
{
    EXPECT_EQ(0u, NsFormat::nextPow2(0));
    EXPECT_EQ(1u, NsFormat::nextPow2(1));
    EXPECT_EQ(4u, NsFormat::nextPow2(3));
    EXPECT_EQ(4u, NsFormat::nextPow2(4));
    EXPECT_EQ(8u, NsFormat::nextPow2(5));
    EXPECT_EQ(2u, NsFormat::mortonEncode2D(0, 1, 2, 2));
    EXPECT_EQ(1u, NsFormat::mortonEncode2D(1, 0, 2, 2));
    EXPECT_EQ(3u, NsFormat::mortonEncode2D(1, 1, 2, 2));
    EXPECT_EQ(4u, NsFormat::mortonEncode2D(2, 0, 2, 2));
}

static void runTiledRoundTrip(unsigned int width, unsigned int height, int format,
                              unsigned int expectedSize)
{
    const unsigned int size = NsFormat::caculateImageSize(width, height, format);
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
            NsPixel::PixValue value{groupId, (unsigned char)(groupId ^ 0xA5),
                                    (unsigned char)(groupId ^ 0x5A), 0xff};
            NsPixel::PixPos pos{x, y};
            ASSERT_EQ(0, NsPixel::setPixValueByFormat(buffer, width, height, value, pos, format));
        }
    }
    for (unsigned int y = 0; y < height; y++)
    {
        for (unsigned int x = 0; x < width; x++)
        {
            const unsigned char groupId = (unsigned char)((y / 2) * chromaCols + (x / 2));
            NsPixel::PixValue value{};
            NsPixel::PixPos pos{x, y};
            ASSERT_EQ(0, NsPixel::getPixValueByFormat(buffer, width, height, value, pos, format));
            EXPECT_EQ(groupId, value.x) << "Y mismatch at (" << x << "," << y << ")";
            EXPECT_EQ((unsigned char)(groupId ^ 0xA5), value.y) << "U mismatch at (" << x << "," << y << ")";
            EXPECT_EQ((unsigned char)(groupId ^ 0x5A), value.z) << "V mismatch at (" << x << "," << y << ")";
        }
    }
    free(buffer);
}

TEST(Nv12TiledSwizzle, TwoToOneSeriesNonPow2Grid)
{
    runTiledRoundTrip(48, 16, NsFormat::IMAGE_FORMAT_NV12_TILED16x8, 1536);
    EXPECT_EQ(0u, NsFormat::caculateImageSize(50, 16, NsFormat::IMAGE_FORMAT_NV12_TILED16x8));
}

TEST(Nv12TiledSwizzle, SquarePaddedSeriesPartialBlocks)
{
    runTiledRoundTrip(10, 10, NsFormat::IMAGE_FORMAT_NV12_TILED4x4, 384);
}

TEST(Nv12TiledSwizzle, SeparateYAndUVPlanes)
{
    // 8x8 with 4x4 tiles -> 2x2 tile grid, Y plane = 4*16 = 64 bytes,
    // UV plane = 32 bytes, total 96.
    const unsigned int width = 8;
    const unsigned int height = 8;
    const int format = NsFormat::IMAGE_FORMAT_NV12_TILED4x4;
    const unsigned int size = NsFormat::caculateImageSize(width, height, format);
    ASSERT_EQ(96u, size);
    unsigned char* buffer = (unsigned char*)malloc(size);
    ASSERT_NE(nullptr, buffer);
    memset(buffer, 0, size);

    // Tile (0,0) pixel (0,0): Y at 0, UV pair at start of UV plane (64).
    NsPixel::PixValue v00{0x10, 0x20, 0x30, 0xff};
    NsPixel::PixPos p00{0, 0};
    ASSERT_EQ(0, NsPixel::setPixValueByFormat(buffer, width, height, v00, p00, format));
    EXPECT_EQ(0x10, buffer[0]);
    EXPECT_EQ(0x20, buffer[64]);
    EXPECT_EQ(0x30, buffer[65]);

    // Tile (1,0) pixel (4,0): Y tile offset = morton(1,0)*16 = 16 (not 24
    // as in the old interleaved-block layout); UV at 64 + morton(1,0)*8 = 72.
    NsPixel::PixValue v10{0x11, 0x21, 0x31, 0xff};
    NsPixel::PixPos p10{4, 0};
    ASSERT_EQ(0, NsPixel::setPixValueByFormat(buffer, width, height, v10, p10, format));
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

