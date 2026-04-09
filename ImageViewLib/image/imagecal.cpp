#include <math.h>
#include <malloc.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>  
#include "imagecal.h"
namespace ImageCal
{
	int expandImageTo2DData(unsigned char* img, int src_w, int src_h, unsigned char** data, int dst_w, int dst_h)
	{
		int edge_w = dst_w - src_w;
		int edge_h = dst_h - src_h;
		for (int i = 0; i < dst_h; i++)
			for (int j = 0; j < dst_w; j++)
			{
				if (i < edge_h || i > dst_h - edge_h || j < edge_w || j > dst_w - edge_w)
					data[i][j] = 0;
				else
					data[i][j] = *(img + (i - edge_h) * src_w + (j - edge_w));
			}
		return 0;
	}
	int shrink2DDataToImage(unsigned char** img, int src_w, int src_h, unsigned char* data, int dst_w, int dst_h)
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
	int convertImageToComplex(unsigned char* img, int w, int h, COMPLEX* data)
	{
		assert(img != NULL);
		assert(data != NULL);
		for (int i = 0; i < h; i++)
			for (int j = 0; j < w; j++)
			{
				COMPLEX* c_ptr = data + i * w + j;
				c_ptr->re = *(img + i * w + j);
				c_ptr->im = 0;
			}
		return 0;
	}

	unsigned char** alloc2DData(int w, int h)
	{
		unsigned char** data = (unsigned char**)malloc(sizeof(unsigned char*) * h);
		for (int i = 0; i < h; i++)
		{
			data[i] = (unsigned char*)malloc(sizeof(unsigned char) * w);
		}
		return data;
	}
	void free2DData(unsigned char** data, int h)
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
	//Matrix Mul
	int MatrixMul2D(unsigned char** img, int image_w, int image_h, double** kernel, int kernel_w, int kernel_h, unsigned char** out)
	{
		assert(img != NULL);
		assert(kernel != NULL);
		assert(out != NULL);
		assert(image_w == kernel_h);
		int tmp = 0;
		int i = 0;
		int j = 0;
		int k = 0;
		for (i = 0; i < image_h; i++)
		{
			for (j = 0; j < kernel_w; j++)
			{
				for (k = 0; k < kernel_h; k++)
				{
					out[i][j] += img[i][k] * kernel[k][j];
				}
			}
		}
		return 0;
	}
	int convolution2D(unsigned char** img, int image_w, int image_h, double** kernel, int kernel_w, int kernel_h, unsigned char** out)
	{
		assert(img != NULL);
		assert(kernel != NULL);
		assert(out != NULL);
		float tmp = 0.0;
		for (int k = 0;k <= image_h - kernel_h;k++)
		{
			for (int r = 0;r <= image_w - kernel_w;r++)
			{
				tmp = 0.0;
				for (int i = 0;i < kernel_h;i++)
				{
					for (int j = 0;j < kernel_w;j++)
					{
						tmp += img[i + k][j + r] * kernel[i][j];
					}
				}
				out[k][r] = (unsigned char)tmp;
			}
		}
		return 0;
	}
	int convert2Dto1D(unsigned char** img, int image_w, int image_h, unsigned char* out)
	{
		assert(img != NULL);
		assert(out != NULL);
		// float *p = out;
		for (int k = 0;k < image_h;k++)
		{
			for (int i = 0;i < image_w;i++)
			{
				out[k * image_w + i] = img[k][i];
			}
		}
		return 0;
	}
	int convert1Dto2D(unsigned char* img, int image_w, int image_h, unsigned char** out)
	{
		assert(img != NULL);
		assert(out != NULL);
		// float *p = out;
		for (int k = 0;k < image_h;k++)
		{
			for (int i = 0;i < image_w;i++)
			{
				out[k][i] = img[k * image_w + i];
			}
		}
		return 0;
	}
	COMPLEX ComplexAdd(COMPLEX c1, COMPLEX c2)
	{
		COMPLEX c;
		c.re = c1.re + c2.re;
		c.im = c1.im + c2.im;
		return c;
	}
	COMPLEX ComplexSub(COMPLEX c1, COMPLEX c2)
	{
		COMPLEX c;
		c.re = c1.re - c2.re;
		c.im = c1.im - c2.im;
		return c;
	}
	COMPLEX ComplexMul(COMPLEX c1, COMPLEX c2)
	{
		COMPLEX c;
		c.re = c1.re * c2.re - c1.im * c2.im;
		c.im = c1.re * c2.im + c2.re * c1.im;
		return c;
	}
	COMPLEX ComplexDiv(COMPLEX c1, COMPLEX c2)
	{
		COMPLEX c, tmp, mid;
		double div = c1.re * c2.re + c1.im * c2.im;
		tmp.re = c2.re;
		tmp.im = c2.im * (-1);
		mid = ComplexMul(c1, tmp);
		c.re = mid.re / div;
		c.im = mid.im / div;
		return c;
	}

	void FFT(COMPLEX* TD, COMPLEX* FD, int power)
	{
		int bfsize, p;
		double angle;
		COMPLEX* W, * X1, * X2, * X;

		int count = 1 << power;
		W = (COMPLEX*)malloc(sizeof(COMPLEX) * count / 2);
		X1 = (COMPLEX*)malloc(sizeof(COMPLEX) * count);
		X2 = (COMPLEX*)malloc(sizeof(COMPLEX) * count);
		for (int i = 0; i < (count / 2); i++)
		{
			angle = -i * pi * 2 / count;
			W[i].re = cos(angle);
			W[i].im = sin(angle);
		}
		memcpy(X1, TD, sizeof(COMPLEX) * count);
		for (int k = 0; k < power; k++)
		{
			for (int j = 0; j < (1 << k); j++)
			{
				bfsize = 1 << (power - k);
				for (int i = 0; i < bfsize / 2; i++)
				{
					p = j * bfsize;
					X2[i + p] = ComplexAdd(X1[i + p], X1[i + p + bfsize / 2]);
					X2[i + p + bfsize / 2] = ComplexMul(ComplexSub(X1[i + p], X1[i + p + bfsize / 2]), W[i * (1 << k)]);
				}
			}
			X = X1;
			X1 = X2;
			X2 = X;
		}
		for (int j = 0; j < count; j++)
		{
			p = 0;
			for (int i = 0; i < power; i++)
			{
				if (j & (1 << i)) p += 1 << (power - i - 1);
			}
			FD[j] = X1[p];
		}
		free(W);
		free(X1);
		free(X2);
	}
	void IFFT(COMPLEX* FD, COMPLEX* TD, int power)
	{
		int count = 0, i = 0;
		COMPLEX* x;
		count = 1 << power;
		x = (COMPLEX*)malloc(sizeof(COMPLEX) * count);
		memcpy(x, FD, sizeof(COMPLEX) * count);
		for (i = 0; i < count; i++)
		{
			x[i].im = -x[i].im;
		}
		FFT(x, TD, power);
		for (i = 0; i < count; i++)
		{
			TD[i].re /= count;
			TD[i].im = -TD[i].im / count;
		}
		free(x);
	}
	void FFT2(COMPLEX* TD, long lWidth, long lHeight, COMPLEX* FD)
	{
		COMPLEX* TempT, * TempF;
		long i;
		long j;

		long w = 1;
		long h = 1;
		int wp = 0;
		int hp = 0;

		while (w < lWidth) {
			w *= 2;
			wp++;
		}

		while (h < lHeight) {
			h *= 2;
			hp++;
		}
		TempT = (COMPLEX*)malloc(sizeof(COMPLEX) * h);
		TempF = (COMPLEX*)malloc(sizeof(COMPLEX) * h);

		for (i = 0; i < w; i++) {
			for (j = 0; j < h; j++) {
				TempT[j] = TD[j * w + i];
			}
			FFT(TempT, TempF, hp);
			for (j = 0; j < h; j++) {
				TD[j * w + i] = TempF[j];
			}
		}
		free(TempT);
		free(TempF);

		TempT = (COMPLEX*)malloc(sizeof(COMPLEX) * w);
		TempF = (COMPLEX*)malloc(sizeof(COMPLEX) * w);

		for (i = 0; i < h; i++)
		{
			for (j = 0; j < w; j++) {
				TempT[j] = TD[i * w + j];
			}
			FFT(TempT, TempF, wp);
			for (j = 0; j < w; j++) {
				FD[i * w + j] = TempF[j];
			}
		}
		free(TempT);
		free(TempF);
	}
	void IFFT2(COMPLEX* TD, long lWidth, long lHeight, COMPLEX* FD)
	{
		COMPLEX* TempT, * TempF;
		long i;
		long j;
		long w = 1;
		long h = 1;
		int wp = 0;
		int hp = 0;
		while (w < lWidth) {
			w *= 2;
			wp++;
		}
		while (h < lHeight) {
			h *= 2;
			hp++;
		}

		TempT = (COMPLEX*)malloc(sizeof(COMPLEX) * w);
		TempF = (COMPLEX*)malloc(sizeof(COMPLEX) * w);

		for (i = 0; i < h; i++) {
			for (j = 0; j < w; j++)
				TempF[j] = FD[i * w + j];
			IFFT(TempF, TempT, wp);
			for (j = 0; j < w; j++)
				FD[i * w + j] = TempT[j];
		}
		free(TempT);
		free(TempF);
		TempT = (COMPLEX*)malloc(sizeof(COMPLEX) * h);
		TempF = (COMPLEX*)malloc(sizeof(COMPLEX) * h);

		for (i = 0; i < w; i++) {
			for (j = 0; j < h; j++)
				TempF[j] = FD[j * w + i];
			IFFT(TempF, TempT, hp);
			for (j = 0; j < h; j++)
				TD[j * w + i] = TempT[j];
		}
		free(TempT);
		free(TempF);
	}
	//Matrix Mul
	int MatrixMulComplex2D(COMPLEX** img, int image_w, int image_h, COMPLEX** kernel, int kernel_w, int kernel_h, COMPLEX** out)
	{
		assert(img != NULL);
		assert(kernel != NULL);
		assert(out != NULL);
		assert(image_w == kernel_h);
		int tmp = 0;
		int i = 0;
		int j = 0;
		int k = 0;
		for (i = 0; i < image_h; i++)
		{
			for (j = 0; j < kernel_w; j++)
			{
				for (k = 0; k < kernel_h; k++)
				{
					out[i][j] = ComplexAdd(out[i][j], ComplexMul(img[i][k], kernel[k][j]));
				}
			}
		}
		return 0;
	}

}