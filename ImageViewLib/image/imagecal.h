#ifndef IMAGE_CAL_H
#define IMAGE_CAL_H

// ============================================================================
// 2D FFT / IFFT for image processing (frequency-domain filtering, etc.)
//
// Uses a complex-number type (Complex) and radix-2 Cooley–Tukey algorithm.
// The FFT operates on power-of-two dimensions: callers must pad inputs.
// ============================================================================

namespace ImageCal
{
constexpr double kPi = 3.14159265359;

    /** @brief Complex number type for FFT computation. */
    struct Complex
    {
        double re;
        double im;
    };

    /** @brief Complex subtraction: c1 - c2. */
    Complex ComplexSub(Complex c1, Complex c2);
    /** @brief Complex multiplication: c1 * c2. */
    Complex ComplexMul(Complex c1, Complex c2);
    /** @brief Complex addition: c1 + c2. */
    Complex ComplexAdd(Complex c1, Complex c2);
    /** @brief Complex division: c1 / c2. */
    Complex ComplexDiv(Complex c1, Complex c2);

    /**
     * @brief 1D Fast Fourier Transform (radix-2, decimation-in-time).
     * @param timeDomain     Input time-domain samples (length = 2^power).
     * @param freqDomain     Output frequency-domain samples (pre-allocated, same length).
     * @param power  Power of two: length = 1 << power.
     */
    void FFT(Complex* timeDomain, Complex* freqDomain, int power);

    /**
     * @brief 1D Inverse Fast Fourier Transform.
     * @param freqDomain     Input frequency-domain samples (length = 2^power).
     * @param timeDomain     Output time-domain samples (pre-allocated, same length).
     * @param power  Power of two: length = 1 << power.
     */
    void IFFT(Complex* freqDomain, Complex* timeDomain, int power);

    /**
     * @brief 2D FFT — FFT each row, then FFT each column.
     * @param timeDomain       Input 2D array (width * height).
     * @param width   Width (must be power of two).
     * @param height  Height (must be power of two).
     * @param freqDomain       Output frequency-domain array (pre-allocated).
     */
    void FFT2(Complex* timeDomain, long width, long height, Complex* freqDomain);

    /**
     * @brief 2D IFFT — inverse of FFT2.
     * @param freqDomain       Input frequency-domain array (width * height).
     * @param width   Width (must be power of two).
     * @param height  Height (must be power of two).
     * @param timeDomain       Output time-domain array (pre-allocated).
     */
    void IFFT2(Complex* timeDomain, long width, long height, Complex* freqDomain);
}
#endif