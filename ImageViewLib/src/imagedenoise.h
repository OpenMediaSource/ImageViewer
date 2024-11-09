#ifndef IMAGE_DENOISE_H
#define IMAGE_DENOISE_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>
#include<algorithm>
#include "imagestruct.h"
#include "imageutils.h"
#include "imagemath.h"

typedef enum _denoise_algoritm{
        DENOISE_ALGRITHM_DEFAULT=0,
        DENOISE_ALGRITHM_AVERAGE,
        DENOISE_ALGRITHM_MIDVALUE,
        DENOISE_ALGRITHM_GAUSSIAN,
        DENOISE_ALGRITHM_MAX
}denoise_algoritm;

int set_denoise_algrithm(int algrithm);
int denoise_image(unsigned char* img,int widht,int height,unsigned char* out);

#endif // RGB2YUV_H
