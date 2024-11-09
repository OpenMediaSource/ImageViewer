#include <assert.h>
#include "imagedenoise.h"
#include "log.h"

static int denoise_algrithm = DENOISE_ALGRITHM_DEFAULT;
static int denoise_by_kernel(unsigned char* image_in,int w,int h,unsigned char* image_out,double **kernel,int kern_w,int kern_h)
{
    assert(image_in != NULL);
    assert(image_out != NULL);

    int img_w = w + kern_w - 1;
    int img_h = h + kern_h - 1;
    unsigned char** img_data=alloc2DData(img_w,img_h);
    expandImageTo2DData(image_in,w,h,img_data,img_w,img_h);
    unsigned char** data=alloc2DData(w,h);
    convolution2D(img_data,img_w,img_h,kernel,kern_w,kern_h,data);
    convert2Dto1D(data,w,h,image_out);
    free2DData(data,h);
    free2DData(img_data,img_h);
    return 0;
}
static int average_denosie(unsigned char *img, int width, int height, unsigned char *out)
{
    int kern_w=3,kern_h=3;
    double kernel[3][3] = {
        {1 / 9.0, 1 / 9.0, 1 / 9.0},
        {1 / 9.0, 1 / 9.0, 1 / 9.0},
        {1 / 9.0, 1 / 9.0, 1 / 9.0}};
    return denoise_by_kernel(img,width,height,out,(double**)kernel,kern_w,kern_h);
}
static int gaussion_denosie(unsigned char *img, int width, int height, unsigned char *out)
{
    int kern_w=3,kern_h=3;
    double kernel[3][3] = {
        {1 / 16.0, 2 / 16.0, 1 / 16.0},
        {2 / 16.0, 4 / 16.0, 2 / 16.0},
        {1 / 16.0, 2 / 16.0, 1 / 16.0}};
    return denoise_by_kernel(img,width,height,out,(double**)kernel,kern_w,kern_h);
}
int set_denoise_algrithm(int algrithm)
{
    denoise_algrithm = algrithm;
    return 0;
}
int denoise_image(unsigned char *img, int width, int height, unsigned char *out)
{
    int ret=0;
    switch (denoise_algrithm)
    {
    case DENOISE_ALGRITHM_DEFAULT:
    case DENOISE_ALGRITHM_AVERAGE:
        ret=average_denosie(img,width,height,out);
        break;
    case DENOISE_ALGRITHM_GAUSSIAN:
        ret=gaussion_denosie(img,width,height,out);
        break;
    default:
        break;
    }

    return ret;
}