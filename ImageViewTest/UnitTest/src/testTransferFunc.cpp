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
        if(buffer.format<=IMAGE_FORMAT_NONE &&buffer.format>=IMAGE_FORMAT_MAX)
            return false;
        return true;
    }
    bool checkParams()
    {
       bool ret=false;
       if(checkParams(testSrcBuffer)&&checkParams(testDstBuffer)&&testSrcBuffer.format!=testDstBuffer.format)
           ret=true;
       return  ret;
    }
    void skipTest()
    {
        std::ostringstream oss;
        oss << "params is invalid"<<std::endl;
        oss <<" src file:"<<testSrcBuffer.file<<std::endl;
        oss <<" src width:"<<testSrcBuffer.width<<std::endl;
        oss <<" src height:"<<testSrcBuffer.height<<std::endl;
        oss <<" src format:"<<mapFormatToString(testSrcBuffer.format)<<std::endl;
        oss <<" dst file::"<<testDstBuffer.file<<std::endl;
        oss <<" dst width:"<<testDstBuffer.width<<std::endl;
        oss <<" dst height:"<<testDstBuffer.height<<std::endl;
        oss <<" dst format:"<<mapFormatToString(testDstBuffer.format)<<std::endl;
        TestBase::skipTest(oss.str());
    }
    bool excute()
    {
        ProcessParamsBuffer p_buffer;
        p_buffer.processType=IMAGE_PROCESS_TRANFER;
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
        int ret=ihander.ProcessImage(p_buffer);
        if(ret)
            return false;

        std::string output=testDstBuffer.file+"/output_"+mapFormatToString(testSrcBuffer.format)+"_"+mapFormatToString(testDstBuffer.format);
        if(isYUVFormat(testDstBuffer.format))
            output+=".yuv";
        else
            output+=".rgb";
        readMemToFile(output.c_str(),dstSize,dstImage);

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
    std::ostringstream oss;
    oss << "params : ";
    oss <<" src file: "<<testSrcBuffer.file;
    oss <<" src width: "<<testSrcBuffer.width;
    oss <<" src height: "<<testSrcBuffer.height;
    oss <<" src format: "<<mapFormatToString(testSrcBuffer.format);
    oss <<" dst file: "<<testDstBuffer.file;
    oss <<" dst width: "<<testDstBuffer.width;
    oss <<" dst height: "<<testDstBuffer.height;
    oss <<" dst format: "<<mapFormatToString(testDstBuffer.format);
    SCOPED_TRACE(oss.str());
    EXPECT_EQ(true,excute());
}

INSTANTIATE_TEST_CASE_P(
    Transfer, TestTransferFunc,
    ::testing::Combine(::testing::ValuesIn(gSrcTransferBuffer),
                ::testing::ValuesIn(gDstTransferBuffer)));
// namespace VAAPI
