#ifndef RGB2YUV_H
#define RGB2YUV_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>
#include<algorithm>
#include "imagestruct.h"
#include "imageutils.h"

int rgb_to_yuv(unsigned char* rgb,int rgb_format,unsigned char* yuv,int yuv_format,unsigned int width,unsigned int height);
int rgb_to_rgb(unsigned char* src,int rgb_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

#endif // RGB2YUV_H
