#ifndef IMAGEROTATE_H
#define IMAGEROTATE_H
#include "imageutils.h"
#include "log.h"
#include <math.h>

// ============================================================================
// Image rotation — rotate a raw image buffer by an arbitrary angle.
// ============================================================================

/**
 * @brief Rotate an image by a given angle (degrees).
 *
 * The output buffer must be pre-allocated with enough space for the
 * rotated result.  Currently supports 90/180/270 degree rotations.
 *
 * @param src       Source pixel buffer.
 * @param srcwidth  Source width in pixels.
 * @param srcheight Source height in pixels.
 * @param dst       Destination pixel buffer (pre-allocated).
 * @param dstwidth  Destination width in pixels.
 * @param dstheight Destination height in pixels.
 * @param format    ImgFormat of both buffers.
 * @param angle     Rotation angle in degrees (positive = clockwise).
 * @return 0 on success, non-zero on failure.
 */
int image_rotate(unsigned char* src, unsigned int srcwidth, unsigned int srcheight,
                 unsigned char* dst, unsigned int dstwidth, unsigned int dstheight,
                 int format, int angle);

#endif // IMAGEROTATE_H
