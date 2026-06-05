#ifndef IMAGE_CAL_H
#define IMAGE_CAL_H

// ============================================================================
// 2D FFT / IFFT for image processing (frequency-domain filtering, etc.)
//
// Uses a complex-number type (COMPLEX) and radix-2 Cooley–Tukey algorithm.
// The FFT operates on power-of-two dimensions: callers must pad inputs.
// ============================================================================

namespace NsImageCal
{
#define pi (double)3.14159265359

    /** @brief Complex number type for FFT computation. */
    typedef struct _COMPLEX
    {
        double re;
        double im;
    }COMPLEX;

    /** @brief Complex subtraction: c1 - c2. */
    COMPLEX ComplexSub(COMPLEX c1, COMPLEX c2);
    /** @brief Complex multiplication: c1 * c2. */
    COMPLEX ComplexMul(COMPLEX c1, COMPLEX c2);
    /** @brief Complex addition: c1 + c2. */
    COMPLEX ComplexAdd(COMPLEX c1, COMPLEX c2);
    /** @brief Complex division: c1 / c2. */
    COMPLEX ComplexDiv(COMPLEX c1, COMPLEX c2);

    /**
     * @brief 1D Fast Fourier Transform (radix-2, decimation-in-time).
     * @param TD     Input time-domain samples (length = 2^power).
     * @param FD     Output frequency-domain samples (pre-allocated, same length).
     * @param power  Power of two: length = 1 << power.
     */
    void FFT(COMPLEX* TD, COMPLEX* FD, int power);

    /**
     * @brief 1D Inverse Fast Fourier Transform.
     * @param FD     Input frequency-domain samples (length = 2^power).
     * @param TD     Output time-domain samples (pre-allocated, same length).
     * @param power  Power of two: length = 1 << power.
     */
    void IFFT(COMPLEX* FD, COMPLEX* TD, int power);

    /**
     * @brief 2D FFT — FFT each row, then FFT each column.
     * @param TD       Input 2D array (lWidth * lHeight).
     * @param lWidth   Width (must be power of two).
     * @param lHeight  Height (must be power of two).
     * @param FD       Output frequency-domain array (pre-allocated).
     */
    void FFT2(COMPLEX* TD, long lWidth, long lHeight, COMPLEX* FD);

    /**
     * @brief 2D IFFT — inverse of FFT2.
     * @param FD       Input frequency-domain array (lWidth * lHeight).
     * @param lWidth   Width (must be power of two).
     * @param lHeight  Height (must be power of two).
     * @param TD       Output time-domain array (pre-allocated).
     */
    void IFFT2(COMPLEX* TD, long lWidth, long lHeight, COMPLEX* FD);
}
#endif