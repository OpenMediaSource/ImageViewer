#ifndef IMAGESCALE_H
#define IMAGESCALE_H
#include "imageutils.h"
#include "log.h"
#include <math.h>
using namespace std;

// ============================================================================
// Image scaling — resize a raw image buffer to new dimensions.
// ============================================================================

/**
 * @brief Scale (resize) an image from source to destination dimensions.
 *
 * Uses a format-aware interpolation appropriate for the pixel layout
 * (e.g. handles planar YUV and packed RGB correctly).
 *
 * @param src       Source pixel buffer.
 * @param srcwidth  Source width in pixels.
 * @param srcheight Source height in pixels.
 * @param dst       Destination pixel buffer (pre-allocated to dstwidth * dstheight * bpp).
 * @param dstwidth  Destination width in pixels.
 * @param dstheight Destination height in pixels.
 * @param format    ImgFormat of both buffers.
 * @return 0 on success, non-zero on failure.
 */
int image_scale(unsigned char* src, unsigned int srcwidth, unsigned int srcheight,
                unsigned char* dst, unsigned int dstwidth, unsigned int dstheight,
                int format);

#endif // IMAGESCALE_H
