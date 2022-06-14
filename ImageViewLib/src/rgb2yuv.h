#ifndef RGB2YUV_H
#define RGB2YUV_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>
#include<algorithm>
#include "imagestruct.h"
#include "imageutils.h"

typedef struct __process_params
{
    unsigned char* src;
    int src_format;
    int src_width;
    int src_height;
    unsigned char* dst;
    int dst_format;
    int dst_width;
    int dst_height;
}process_params;

int rgb_to_yuv(unsigned char* rgb,int rgb_format,unsigned char* yuv,int yuv_format,int width, int height);
int rgb_to_rgb(unsigned char* src,int rgb_format,unsigned char* dst,int dst_format,int width, int height);

#endif // RGB2YUV_H
