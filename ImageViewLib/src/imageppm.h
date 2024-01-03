#ifndef __IMAGE_PPM_H__
#define __IMAGE_PPM_H__
#include <stdint.h>
typedef struct _PPM_INFO_HEADER
{
    char type[16];
    int width;
    int height;
    int maxValue;
}PPM_INFO_HEADER;
#endif