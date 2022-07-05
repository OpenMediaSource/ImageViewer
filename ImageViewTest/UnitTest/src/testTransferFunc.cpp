#include "test.h"

class TestTransferFunc : public TestBase, public ::testing::WithParamInterface<std::tuple<TestTransferParamsBuffer, TestTransferParamsBuffer>> {
public:
    TestTransferFunc():testSrcBuffer(::testing::get<0>(GetParam())),testDstBuffer(::testing::get<1>(GetParam()))
    {
    }
    ~TestTransferFunc(){}
    bool checkParams(TestTransferParamsBuffer& buffer)
    {
        if((buffer.file.empty()))
            return  false;
        if((buffer.width==0) ||(buffer.height==0))
            return  false;
        if(buffer.format>IMAGE_FORMAT_NONE &&buffer.format<IMAGE_FORMAT_MAX)
            return false;
        return true;
    }
    bool checkParams()
    {
        return  checkParams(testSrcBuffer)&&checkParams(testDstBuffer);
    }
    void skipTest()
    {
        std::ostringstream oss;
        oss << "params is invalid";
        oss <<"buffer.srcData:"<<testSrcBuffer.file;
        oss <<"buffer.dstData:"<<testDstBuffer.file;
        oss <<"buffer.width:"<<testSrcBuffer.width;
        oss <<"buffer.height:"<<testSrcBuffer.height;
        oss <<"buffer.srcFormat:"<<testSrcBuffer.format;
        oss <<"buffer.dstFormat:"<<testDstBuffer.format;
        TestBase::skipTest(oss.str());
    }
    bool excute()
    {
        ProcessParamsBuffer p_buffer;
        TransferParamsBuffer& buffer=p_buffer.transBuffer;
        buffer.width=testSrcBuffer.width;
        buffer.height=testSrcBuffer.height;
        buffer.srcFormat=(ImgFormat)testSrcBuffer.format;
        buffer.dstFormat=(ImgFormat)testDstBuffer.format;

        unsigned int srcSize=caculateImageSize(testSrcBuffer.width,testSrcBuffer.height,testSrcBuffer.format);
        unsigned char* srcImage=(unsigned char*)malloc(srcSize);
        readFileToMem(testSrcBuffer.file.c_str(),srcSize,srcImage);
        buffer.srcData=srcImage;
        unsigned int dstSize=caculateImageSize(testDstBuffer.width,testDstBuffer.height,testDstBuffer.format);
        unsigned char* dstImage=(unsigned char*)malloc(dstSize);
        buffer.dstData=dstImage;

        ImageHander ihander((ImgFormat)testSrcBuffer.format);
        ihander.ProcessImage(p_buffer);
        readMemToFile(testDstBuffer.file.c_str(),dstSize,dstImage);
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
    excute();
}

INSTANTIATE_TEST_CASE_P(
    Transfer, TestTransferFunc,
    ::testing::Combine(::testing::ValuesIn(gTransferBuffer),
                ::testing::ValuesIn(gTransferBuffer)));
// namespace VAAPI
