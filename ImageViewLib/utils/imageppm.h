#ifndef __IMAGE_PPM_H__
#define __IMAGE_PPM_H__
#include <stdint.h>
//Plain (ASCII)	P1 (PBM) / P2 (PGM) / P3 (PPM)
//Raw (Binary)	P4 (PBM) / P5 (PGM) / P6 (PPM)
typedef enum _PPMType
{
    PPMType_FMT_P1,
    PPMType_FMT_P2,
    PPMType_FMT_P3,
    PPMType_FMT_P4,
    PPMType_FMT_P5,
    PPMType_FMT_P6
}PPMType;
typedef struct _PPM_INFO_HEADER
{
    PPMType type;
    int width;
    int height;
    int channels;
    int maxValue;
}PPM_INFO_HEADER;

int PPMRead(const char* filename,unsigned char* &image,PPM_INFO_HEADER* header);
int PPMWrite(const char* filename,unsigned char *image,PPM_INFO_HEADER* header);
#endif