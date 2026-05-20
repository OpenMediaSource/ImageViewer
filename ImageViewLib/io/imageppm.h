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

int PpmRead(const char* filename,int & width,int &height,int & channels,int& type,unsigned char* &image);
int PpmWrite(const char* filename,int  width,int height,int channels,int type,unsigned char *image);
#endif