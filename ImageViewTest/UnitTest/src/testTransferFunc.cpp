#include "test.h"
#include "image.h"
#include "imageformat.h"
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
