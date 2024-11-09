
#ifndef IMAGE_MATH_H
#define IMAGE_MATH_H

int convolution2D(float** img,int image_w,int image_h,float** kernel,int kernel_w,int kernel_h,float** out);
int convert2Dto1D(float **img, int image_w, int image_h, float *out);

#define pi (double)3.14159265359

/*复数定义*/
typedef struct _COMPLEX
{
	double re;
	double im;
}COMPLEX;
COMPLEX Sub(COMPLEX c1, COMPLEX c2);
COMPLEX Mul(COMPLEX c1, COMPLEX c2);
COMPLEX Add(COMPLEX c1, COMPLEX c2);
COMPLEX Div(COMPLEX c1, COMPLEX c2);
void FFT(COMPLEX * TD, COMPLEX * FD, int power);
void IFFT(COMPLEX *FD, COMPLEX *TD, int power);
void FFT2(COMPLEX * TD, long lWidth, long lHeight, COMPLEX  * FD);
void IFFT2(COMPLEX *TD, long lWidth, long lHeight, COMPLEX * FD);

#endif