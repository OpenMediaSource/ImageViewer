#ifndef _IMAGE_TIFF_H_
#define _IMAGE_TIFF_H_
#include <stdio.h>


typedef struct _TIFF_INFO_HEADER
{
    int width;
    int height;
    int channels;
}TIFF_INFO_HEADER;

int TiffRead(unsigned char* Image, const char* filename,TIFF_INFO_HEADER* header);
int TiffWrite(const char* filename,unsigned char *image,TIFF_INFO_HEADER* header);
#endif