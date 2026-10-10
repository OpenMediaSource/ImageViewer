#include <math.h>
#include <malloc.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>  
#include "imagecal.h"
namespace ImageCal
{
	Complex ComplexAdd(Complex c1, Complex c2)
	{
		Complex c;
		c.re = c1.re + c2.re;
		c.im = c1.im + c2.im;
		return c;
	}
	Complex ComplexSub(Complex c1, Complex c2)
	{
		Complex c;
		c.re = c1.re - c2.re;
		c.im = c1.im - c2.im;
		return c;
	}
	Complex ComplexMul(Complex c1, Complex c2)
	{
		Complex c;
		c.re = c1.re * c2.re - c1.im * c2.im;
		c.im = c1.re * c2.im + c2.re * c1.im;
		return c;
	}
	Complex ComplexDiv(Complex c1, Complex c2)
	{
		Complex c, tmp, mid;
		double div = c1.re * c2.re + c1.im * c2.im;
		tmp.re = c2.re;
		tmp.im = c2.im * (-1);
		mid = ComplexMul(c1, tmp);
		c.re = mid.re / div;
		c.im = mid.im / div;
		return c;
	}

	void FFT(Complex* timeDomain, Complex* freqDomain, int power)
	{
		int bfsize, p;
		double angle;
		Complex* W, * X1, * X2, * X;

		int count = 1 << power;
		W = (Complex*)malloc(sizeof(Complex) * count / 2);
		X1 = (Complex*)malloc(sizeof(Complex) * count);
		X2 = (Complex*)malloc(sizeof(Complex) * count);
		for (int i = 0; i < (count / 2); i++)
		{
			angle = -i * kPi * 2 / count;
			W[i].re = cos(angle);
			W[i].im = sin(angle);
		}
		memcpy(X1, timeDomain, sizeof(Complex) * count);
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
			freqDomain[j] = X1[p];
		}
		free(W);
		free(X1);
		free(X2);
	}
	void IFFT(Complex* freqDomain, Complex* timeDomain, int power)
	{
		int count = 0, i = 0;
		Complex* x;
		count = 1 << power;
		x = (Complex*)malloc(sizeof(Complex) * count);
		memcpy(x, freqDomain, sizeof(Complex) * count);
		for (i = 0; i < count; i++)
		{
			x[i].im = -x[i].im;
		}
		FFT(x, timeDomain, power);
		for (i = 0; i < count; i++)
		{
			timeDomain[i].re /= count;
			timeDomain[i].im = -timeDomain[i].im / count;
		}
		free(x);
	}
	void FFT2(Complex* timeDomain, long width, long height, Complex* freqDomain)
	{
		Complex* TempT, * TempF;
		long i;
		long j;

		long w = 1;
		long h = 1;
		int wp = 0;
		int hp = 0;

		while (w < width) {
			w *= 2;
			wp++;
		}

		while (h < height) {
			h *= 2;
			hp++;
		}
		TempT = (Complex*)malloc(sizeof(Complex) * h);
		TempF = (Complex*)malloc(sizeof(Complex) * h);

		for (i = 0; i < w; i++) {
			for (j = 0; j < h; j++) {
				TempT[j] = timeDomain[j * w + i];
			}
			FFT(TempT, TempF, hp);
			for (j = 0; j < h; j++) {
				timeDomain[j * w + i] = TempF[j];
			}
		}
		free(TempT);
		free(TempF);

		TempT = (Complex*)malloc(sizeof(Complex) * w);
		TempF = (Complex*)malloc(sizeof(Complex) * w);

		for (i = 0; i < h; i++)
		{
			for (j = 0; j < w; j++) {
				TempT[j] = timeDomain[i * w + j];
			}
			FFT(TempT, TempF, wp);
			for (j = 0; j < w; j++) {
				freqDomain[i * w + j] = TempF[j];
			}
		}
		free(TempT);
		free(TempF);
	}
	void IFFT2(Complex* timeDomain, long width, long height, Complex* freqDomain)
	{
		Complex* TempT, * TempF;
		long i;
		long j;
		long w = 1;
		long h = 1;
		int wp = 0;
		int hp = 0;
		while (w < width) {
			w *= 2;
			wp++;
		}
		while (h < height) {
			h *= 2;
			hp++;
		}

		TempT = (Complex*)malloc(sizeof(Complex) * w);
		TempF = (Complex*)malloc(sizeof(Complex) * w);

		for (i = 0; i < h; i++) {
			for (j = 0; j < w; j++)
				TempF[j] = freqDomain[i * w + j];
			IFFT(TempF, TempT, wp);
			for (j = 0; j < w; j++)
				freqDomain[i * w + j] = TempT[j];
		}
		free(TempT);
		free(TempF);
		TempT = (Complex*)malloc(sizeof(Complex) * h);
		TempF = (Complex*)malloc(sizeof(Complex) * h);

		for (i = 0; i < w; i++) {
			for (j = 0; j < h; j++)
				TempF[j] = freqDomain[j * w + i];
			IFFT(TempF, TempT, hp);
			for (j = 0; j < h; j++)
				timeDomain[j * w + i] = TempT[j];
		}
		free(TempT);
		free(TempF);
	}
}