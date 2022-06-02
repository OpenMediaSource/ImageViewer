#ifndef IMAGEROTATE_H
#define IMAGEROTATE_H
#include "imageutils.h"
#include "imagestruct.h"
#include "log.h"
#include <math.h>



int image_rotate(unsigned char* src,int srcwidth,int srcheight,
                 unsigned char* dst,int dstwidth,int dstheight,
                 int format,int angle);
int image_rotate(unsigned char* src,int srcwidth,int srcheight,
                 unsigned char* dst,int dstwidth,int dstheight,
                 int format,double degree);
#endif // IMAGEROTATE_H
