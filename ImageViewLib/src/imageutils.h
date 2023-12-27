#ifndef IMAGEUTILS_H
#define IMAGEUTILS_H

#include <iostream>
#include <memory>
#include <vector>
#include <stdlib.h>
#include <strings.h>
#include <unistd.h>
#include "imagestruct.h"

using namespace std;

unsigned int caculateImageSize(unsigned int width,unsigned int height,int format);
unsigned int getImageBitsPerPix(int format);
int readMemToFile(const char* filename,int size,unsigned char *image);
int readFileToMem(const char* filename,int size,unsigned char *image);
int mapStringToFormat(string value);
string mapFormatToString(int value);
unsigned long getCurrentTime();
bool isNormalFormat(ImgFormat format);
bool isRGBFormat(ImgFormat format);
bool isYUVFormat(ImgFormat format);
bool isGRAYFormat(ImgFormat format);
int getPixValueByFormat(unsigned char* src,unsigned int width,unsigned int height,PixValue& p_value,PixPos& p_pos,int format);
int setPixValueByFormat(unsigned char* src,unsigned int width,unsigned int height,PixValue& p_value,PixPos& p_pos,int format);
std::vector<ImgFormat> querySupportFormats();

#endif // IMAGEUTILS_H
