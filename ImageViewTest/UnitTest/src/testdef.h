#ifndef TESTDEF_H
#define TESTDEF_H

#include <iostream>
#include <string>
#include <vector>
#include "imageformat.h"

struct TestTransferParamsBuffer
{
    std::string file;
    unsigned int width;
    unsigned int height;
    Format::ImgFormat format;
};
typedef  std::vector<TestTransferParamsBuffer>  TestTransferParamsBufferVec;



#endif // TESTDEF_H
