#include <assert.h>
#include "imagedenoise.h"
#include "log.h"

static int denoise_algrithm = DENOISE_ALGRITHM_DEFAULT;
static int expand_image_to_2d_data(unsigned char* img,int src_w,int src_h,unsigned char** data,int dst_w,int dst_h)
{
    int edge_w=dst_w-src_w;
    int edge_h=dst_h-src_h;
    for (int i = 0; i < dst_h; i++)
        for (int j = 0; j < dst_w; j++)
        {
            if (i < edge_h || i > dst_h - edge_h || j < edge_w || j > dst_w - edge_w)
                data[i][j] == 0;
            else
                data[i][j] = *(img + (i - edge_h) * src_w + (j - edge_w));
        }
    return 0;
}
static int shrink_2d_data_to_image(unsigned char** img,int src_w,int src_h,unsigned char* data,int dst_w,int dst_h)
{
    int edge_w = src_w - dst_w;
    int edge_h = src_h - dst_h;
    for (int i = 0; i < dst_h; i++)
        for (int j = 0; j < dst_w; j++)
        {
            *(data + i * src_w + j) = img[i + edge_h][j + edge_w];
        }
    return 0;
}
static unsigned char **alloc_2d_data(int w, int h)
{
    unsigned char **data = (unsigned char **)malloc(sizeof(unsigned char *) * h);
    for (int i = 0; i < h; i++)
    {
        data[i] = (unsigned char *)malloc(sizeof(unsigned char) * w);
    }
    return data;
}
static unsigned char **free_2d_data(unsigned char **data, int h)
{
    assert(data != NULL);
    for (int i = 0; i < h; i++)
    {
        if (data[i])
            free(data[i]);
    }
    if (data)
        free(data);
}
static int denoise_by_kernel(unsigned char* image_in,int w,int h,unsigned char* image_out,double **kernel,int kern_w,int kern_h)
{
    assert(image_in != NULL);
    assert(image_out != NULL);

    int img_w = w + kern_w - 1;
    int img_h = h + kern_h - 1;
    unsigned char** img_data=alloc_2d_data(img_w,img_h);
    expand_image_to_2d_data(image_in,w,h,img_data,img_w,img_h);
    unsigned char** data=alloc_2d_data(w,h);
    convolution2D(img_data,img_w,img_h,kernel,kern_w,kern_h,data);
    convert2Dto1D(data,w,h,image_out);
    free_2d_data(data,h);
    free_2d_data(img_data,img_h);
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