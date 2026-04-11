
#ifndef IMAGE_CAL_H
#define IMAGE_CAL_H
using namespace NsImage;
namespace NsImageCal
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
}
#endif