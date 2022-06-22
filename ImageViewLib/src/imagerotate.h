#ifndef IMAGEROTATE_H
#define IMAGEROTATE_H
#include "imageutils.h"
#include "imagestruct.h"
#include "log.h"
#include <math.h>



int image_rotate(unsigned char* src,unsigned int srcwidth,unsigned int srcheight,
                 unsigned char* dst,unsigned int dstwidth,unsigned int dstheight,
                 int format,int angle);

#endif // IMAGEROTATE_H
