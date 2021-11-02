#ifndef IMAGEROTATE_H
#define IMAGEROTATE_H
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>
#include <math.h>

#include "imageutils.h"
#include "imagestruct.h"

int image_rotate(unsigned char* src,int srcwidth,int srcheight,
                 unsigned char* dst,int dstwidth,int dstheight,
                 int format,int angle);
int image_rotate(unsigned char* src,int srcwidth,int srcheight,
                 unsigned char* dst,int dstwidth,int dstheight,
                 int format,double degree);
#endif // IMAGEROTATE_H
