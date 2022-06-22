#ifndef IMAGESCALE_H
#define IMAGESCALE_H
#include "imageutils.h"
#include "imagestruct.h"
#include "log.h"
#include <math.h>
using namespace std;
int image_scale(unsigned char* src,unsigned int srcwidth,unsigned int srcheight,unsigned char* dst,unsigned int dstwidth,unsigned int dstheight,int format);

#endif // IMAGESCALE_H
