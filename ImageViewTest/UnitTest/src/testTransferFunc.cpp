#include "test.h"



class TestTransferFunc : public TestBase, public ::testing::WithParamInterface<TransferParamsBuffer> {
public:
    TestTransferFunc(){}
    ~TestTransferFunc(){}

};

TEST_P(TestTransferFunc, TransferWithOutData)
{
//    if (not isSupported(profile, entrypoint)) {
//        skipTest(profile, entrypoint);
//        return;
//    }
}

INSTANTIATE_TEST_CASE_P(
    Transfer, TestTransferFunc,
    ::testing::ValuesIn(gTransferBuffer));
// namespace VAAPI
