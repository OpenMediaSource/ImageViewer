#include <math.h>
#include <malloc.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>  
#include "imagecal.h"
namespace NsImageCal
{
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
}