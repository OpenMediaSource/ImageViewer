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
bool isRGBFormat(ImgFormat format);
bool isYUVFormat(ImgFormat format);
bool isGRAYFormat(ImgFormat format);
int get_pix_value_by_format(unsigned char* src,int width,int height,pix_value& p_value,pix_pos& p_pos,int format);
int set_pix_value_by_format(unsigned char* src,int width,int height,pix_value& p_value,pix_pos& p_pos,int format);

#endif // IMAGEUTILS_H
