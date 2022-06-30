#include "test.h"



class TestTransferFunc : public TestBase, public ::testing::WithParamInterface<TestTransferParamsBuffer> {
public:
    TestTransferFunc():testBuffer(GetParam())
    {}
    ~TestTransferFunc(){}
    bool checkParams()
    {
        if((testBuffer.in.empty()) ||(testBuffer.out.empty()))
            return  false;
        if((testBuffer.width==0) ||(testBuffer.height==0))
            return  false;
        if(testBuffer.srcFormat>IMAGE_FORMAT_NONE &&testBuffer.srcFormat<IMAGE_FORMAT_MAX)
            return false;
        if(testBuffer.dstFormat>IMAGE_FORMAT_NONE &&testBuffer.dstFormat<IMAGE_FORMAT_MAX)
            return false;
        return true;
    }

    void skipTest()
    {
        std::ostringstream oss;
        oss << "params is invalid";
        oss <<"buffer.srcData:"<<testBuffer.in;
        oss <<"buffer.dstData:"<<testBuffer.out;
        oss <<"buffer.width:"<<testBuffer.width;
        oss <<"buffer.height:"<<testBuffer.height;
        oss <<"buffer.srcFormat:"<<testBuffer.srcFormat;
        oss <<"buffer.dstFormat:"<<testBuffer.dstFormat;
        TestBase::skipTest(oss.str());
    }
    bool excute()
    {
        ProcessParamsBuffer p_buffer;
        TransferParamsBuffer& buffer=p_buffer.transBuffer;
        buffer.width=testBuffer.width;
        buffer.height=testBuffer.height;
        buffer.srcFormat=(ImgFormat)testBuffer.srcFormat;
        buffer.dstFormat=(ImgFormat)testBuffer.dstFormat;

        unsigned int srcSize=caculateImageSize(testBuffer.width,testBuffer.height,testBuffer.srcFormat);
        unsigned char* srcImage=(unsigned char*)malloc(srcSize);
        readFileToMem(testBuffer.in.c_str(),srcSize,srcImage);
        buffer.srcData=srcImage;
        unsigned int dstSize=caculateImageSize(testBuffer.width,testBuffer.height,testBuffer.dstFormat);
        unsigned char* dstImage=(unsigned char*)malloc(dstSize);
        buffer.dstData=dstImage;

        ImageHander ihander((ImgFormat)testBuffer.srcFormat);
        ihander.ProcessImage(p_buffer);
        readMemToFile(testBuffer.out.c_str(),dstSize,dstImage);
        free(srcImage);
        free(dstImage);
        return true;
    };

protected:
    TestTransferParamsBuffer testBuffer;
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
    ::testing::ValuesIn(gTransferBuffer));
// namespace VAAPI
