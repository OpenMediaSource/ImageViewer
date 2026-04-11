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

unsigned long getCurrentTime();
int writeMemToFile(const char* filename,int size,unsigned char *image);
int readFileToMem(const char* filename,int size,unsigned char *image);
std::string getFileExtension(const std::string& filename);
#endif // IMAGEUTILS_H
