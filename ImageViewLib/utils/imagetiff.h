#ifndef _IMAGE_TIFF_H_
#define _IMAGE_TIFF_H_
#include <stdio.h>
int TiffRead(const char* filename, int& width, int& height, int& channels, unsigned char*& image);
int TiffWrite(const char* filename,int width, int height, int channels, unsigned char* image);
#endif