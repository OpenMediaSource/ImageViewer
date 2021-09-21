#ifndef IMAGEUTILS_H
#define IMAGEUTILS_H
#include "imagehander.h"
#include "log.h"
#include <memory>
#include <map>
#include <string>
#include <unistd.h>
using namespace std;

unsigned int caculateImageSize(unsigned int width,unsigned int height,int format);
unsigned int getImageBitsPerPix(int format);
int readMemToFile(const char* filename,int size,unsigned char *image);
int readFileToMem(const char* filename,int size,unsigned char *image);
int mapStringToFormat(string value);
string mapFormatToString(int value);
unsigned long getCurrentTime();
#endif // IMAGEUTILS_H
