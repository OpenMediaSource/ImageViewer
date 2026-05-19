#ifndef IMAGEUTILS_H
#define IMAGEUTILS_H

#include <iostream>
#include <memory>
#include <vector>
#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#include <unistd.h>
#else
#include <io.h>
#include <windows.h>
#endif

using namespace std;
namespace NsUtils
{
    unsigned long getCurrentTime();
    std::string getFileExtension(const std::string& filename);
    long long getFileSize(const std::string& filePath);
};
#endif // IMAGEUTILS_H
