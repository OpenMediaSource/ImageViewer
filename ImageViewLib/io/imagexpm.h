#ifndef _IMAGE_XXM_H_
#define _IMAGE_XXM_H_

#include <string>
#include "imagebuffer.h"

/**
 * Read an XBM (X BitMap) file.
 * XBM is a C header containing #define for width/height and a static array of
 * bits.  Output is one 8-bit channel per pixel (0 = white, 255 = black).
 *
 * @param filename  Input XBM file path.
 * @param out       [out] Decoded grayscale pixels.
 * @return          true on success, false on error.
 */
bool XbmRead(const char* filename, Image::ImageBuffer& out);

/**
 * Write an XBM file from 8-bit pixels.
 *
 * @param filename  Output XBM file path.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param pixels    Row-major 8-bit pixel data.
 * @return          true on success, false on error.
 */
bool XbmWrite(const std::string& filename, int width, int height,
              unsigned char* pixels);

/**
 * Read an XPM3 image file.
 * Supports transparent colours ("None") and hexadecimal colour specs.
 *
 * @param filename  Input XPM file path.
 * @param out       [out] Decoded RGB or RGBA pixels.
 * @return          true on success, false on error.
 */
bool XpmRead(const char* filename, Image::ImageBuffer& out);

/**
 * Write an XPM file from 8-bit pixels.
 *
 * @param filename  Output XPM file path.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param channels  3 for RGB, 4 for RGBA.
 * @param pixels    Row-major interleaved pixel data.
 * @return          true on success, false on error.
 */
bool XpmWrite(const std::string& filename, int width, int height,
              int channels, unsigned char* pixels);

#endif
