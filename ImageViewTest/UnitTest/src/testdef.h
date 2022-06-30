#ifndef TESTDEF_H
#define TESTDEF_H

#include <iostream>
#include <string>
#include <vector>
#include "imagestruct.h"

typedef struct _TestTransferBuffer
{
    std::string in;
    std::string out;
    unsigned int width;
    unsigned int height;
    ImgFormat srcFormat;
    ImgFormat dstFormat;
}TestTransferParamsBuffer;
typedef  std::vector<TestTransferParamsBuffer>  TestTransferParamsBufferVec;



#endif // TESTDEF_H
