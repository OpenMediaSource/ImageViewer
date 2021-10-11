#ifndef IMAGESCALE_H
#define IMAGESCALE_H
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>
#include <math.h>

#include "imageutils.h"
#include "imagestruct.h"

int image_scale(unsigned char* src,int srcwidth,int srcheight,unsigned char* dst,int dstwidth,int dstheight,int format);

#endif // IMAGESCALE_H
