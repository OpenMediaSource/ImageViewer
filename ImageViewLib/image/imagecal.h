
#ifndef IMAGE_CAL_H
#define IMAGE_CAL_H

namespace ImageCal
{
#define pi (double)3.14159265359

    typedef struct _COMPLEX
    {
        double re;
        double im;
    }COMPLEX;
    COMPLEX ComplexSub(COMPLEX c1, COMPLEX c2);
    COMPLEX ComplexMul(COMPLEX c1, COMPLEX c2);
    COMPLEX ComplexAdd(COMPLEX c1, COMPLEX c2);
    COMPLEX ComplexDiv(COMPLEX c1, COMPLEX c2);
    void FFT(COMPLEX* TD, COMPLEX* FD, int power);
    void IFFT(COMPLEX* FD, COMPLEX* TD, int power);
    void FFT2(COMPLEX* TD, long lWidth, long lHeight, COMPLEX* FD);
    void IFFT2(COMPLEX* TD, long lWidth, long lHeight, COMPLEX* FD);
    int convolution2D(unsigned char** img, int image_w, int image_h, double** kernel, int kernel_w, int kernel_h, unsigned char** out);
    int convert2Dto1D(unsigned char** img, int image_w, int image_h, unsigned char* out);
    int convert1Dto2D(unsigned char* img, int image_w, int image_h, unsigned char** out);
    void free2DData(unsigned char** data, int h);
    unsigned char** alloc2DData(int w, int h);
    int shrink2DDataToImage(unsigned char** img, int src_w, int src_h, unsigned char* data, int dst_w, int dst_h);
    int expandImageTo2DData(unsigned char* img, int src_w, int src_h, unsigned char** data, int dst_w, int dst_h);
}
#endif