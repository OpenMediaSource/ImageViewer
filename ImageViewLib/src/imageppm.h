#ifndef __IMAGE_PPM_H__
#define __IMAGE_PPM_H__
#include <stdint.h>
typedef struct _PPM_INFO_HEADER
{
    int type;
    int width;
    int height;
    int maxValue;
}PPM_INFO_HEADER;
int readPPMDataFromFile(const char* filename,unsigned char* &image,PPM_INFO_HEADER* header);
int writePPMDataToFile(const char* filename,unsigned char *image,PPM_INFO_HEADER* header);
#endif