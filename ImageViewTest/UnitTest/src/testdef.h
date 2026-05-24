#ifndef TESTDEF_H
#define TESTDEF_H

#include <iostream>
#include <string>
#include <vector>
#include "imageformat.h"

typedef struct _TestTransferBuffer
{
    std::string file;
    unsigned int width;
    unsigned int height;
    NsFormat::ImgFormat format;
}TestTransferParamsBuffer;
typedef  std::vector<TestTransferParamsBuffer>  TestTransferParamsBufferVec;



#endif // TESTDEF_H
