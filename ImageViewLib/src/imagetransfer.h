#ifndef IMAGE_TRANSFER_H
#define IMAGE_TRANSFER_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>
#include<algorithm>
#include "imagestruct.h"
#include "imageutils.h"

#define DECLARE_TRANSTR_ALGORITHM_CALL(a, b) \
        int set_##a_to_##b_algoritm(int algorithm);

typedef enum _transfer_algoritm{
        ALGORITHM_DEFAULT=0,
        ALGORITHM_RAW2RGB_BILIEANER,
        ALGORITHM_RAW2RGB_NEAREST,
        ALGORITHM_RAW2RGB_HQLIEANER,
        ALGORITHM_RAW2RGB_EDGE_SENSE,
        ALGORITHM_MAX
}transfer_algoritm;

/***************rgb to others data format************************/
DECLARE_TRANSTR_ALGORITHM_CALL(rgb,yuv)
int rgb_to_yuv(unsigned char* rgb,int rgb_format,unsigned char* yuv,int yuv_format,unsigned int width,unsigned int height);

DECLARE_TRANSTR_ALGORITHM_CALL(rgb,rgb)
int rgb_to_rgb(unsigned char* src,int rgb_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

DECLARE_TRANSTR_ALGORITHM_CALL(rgb,raw)
int rgb_to_raw(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

DECLARE_TRANSTR_ALGORITHM_CALL(raw,rgb)
int raw_to_rgb(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

/***************rgb to others data format************************/

/***************yuv to others data format************************/

//read GRAY data
int y16_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);
int Y8_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);
int Y800_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);


//the realization function
int yuv_to_rgb(unsigned char* yuv,int yuv_foramt,unsigned char* rgb,int rgb_foramt,unsigned int width,unsigned int height);
int yuv_to_yuv(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

/**************************************YUV内部格式转换****************************************/
int p208_to_yv16(unsigned char* P208, unsigned char* yv16, int width, int height);
int nv12_to_i420(unsigned char* nv12, unsigned char*i420p, int width, int height);
int nv21_to_i420(const unsigned char* nv21, unsigned char* i420p,int image_width, int image_height);
int yuyv_to_i420(const unsigned char *yuyv, unsigned char *i420, unsigned int width, unsigned int height);

/***************yuv to others data format************************/



/***************raw to others data format************************/

DECLARE_TRANSTR_ALGORITHM_CALL(raw,rgb)
int raw_to_rgb(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

DECLARE_TRANSTR_ALGORITHM_CALL(raw,raw)
int raw_to_raw(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

/***************raw to others data format************************/
#endif // RGB2YUV_H
