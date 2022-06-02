#ifndef IMAGESCALE_H
#define IMAGESCALE_H
#include "imageutils.h"
#include "imagestruct.h"
#include "log.h"
#include <math.h>
using namespace std;
int image_scale(unsigned char* src,int srcwidth,int srcheight,unsigned char* dst,int dstwidth,int dstheight,int format);

#endif // IMAGESCALE_H
