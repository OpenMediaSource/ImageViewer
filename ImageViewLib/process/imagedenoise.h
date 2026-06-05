#ifndef IMAGE_DENOISE_H
#define IMAGE_DENOISE_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>
#include <algorithm>
#include "imageutils.h"

// ============================================================================
// Image denoising — spatial noise reduction filters.
// ============================================================================

/** @brief Supported denoising algorithms. */
typedef enum _denoise_algoritm{
    DENOISE_ALGRITHM_DEFAULT = 0,  ///< Default algorithm
    DENOISE_ALGRITHM_AVERAGE,      ///< Moving-average (box blur)
    DENOISE_ALGRITHM_MIDVALUE,     ///< Median filter
    DENOISE_ALGRITHM_GAUSSIAN,     ///< Gaussian blur
    DENOISE_ALGRITHM_MAX
}denoise_algoritm;

/**
 * @brief Select the active denoising algorithm.
 * @param algrithm  One of denoise_algoritm values.
 * @return 0 on success.
 */
int set_denoise_algrithm(int algrithm);

/**
 * @brief Apply the selected denoising algorithm to an image.
 * @param img     Source pixel buffer (8-bit per channel).
 * @param width   Image width in pixels.
 * @param height  Image height in pixels.
 * @param out     Destination buffer (pre-allocated, same size as input).
 * @return 0 on success.
 */
int denoise_image(unsigned char* img, int width, int height, unsigned char* out);

#endif
