#ifndef __IMAGE_QOI_H__
#define __IMAGE_QOI_H__

#include "imagedefines.h"
#include "imagebuffer.h"

// ============================================================================
// QOI (Quite OK Image) I/O �?native decoder and encoder.
//
// QOI is a lossless 8-bit RGB/RGBA format (https://qoiformat.org/).
// ============================================================================

/**
 * @brief Read a QOI file and decode to raw 8-bit interleaved pixels.
 *
 * Decodes into a new ImageBuffer.  The buffer owns its pixels and remains
 * valid independently of any other decode.
 *
 * @param filename  Path to the QOI file.
 * @param out       [out] Decoded RGB/RGBA pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int QoiRead(const char* filename, Image::ImageBuffer& out);

/**
 * @brief Encode 8-bit RGB/RGBA pixels to a QOI file.
 *
 * @param filename  Path to the output QOI file.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param channels  3 for RGB, 4 for RGBA.
 * @param data      Tightly packed row-major interleaved pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int QoiWrite(const char* filename, int width, int height,
             int channels, const unsigned char* data);

#endif
