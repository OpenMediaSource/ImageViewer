#ifndef __IMAGE_WEBP_H__
#define __IMAGE_WEBP_H__

#include "imagedefines.h"
#include "imagebuffer.h"

// ============================================================================
// WebP image I/O — requires libwebp (guarded by HAS_LIBWEBP).
//
// Decode and encode both use libwebp.
// ============================================================================

/**
 * @brief Read a WebP file and decode to raw 8-bit RGBA pixel data.
 *
 * Decodes into a new ImageBuffer.  The buffer owns its pixels through
 * ImageBuffer::owner and remains valid independently of any other decode.
 *
 * @param filename  Path to the WebP file.
 * @param out       [out] Decoded RGBA pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int WebpRead(const char* filename, Image::ImageBuffer& out);

/**
 * @brief Write raw 8-bit pixel data to a WebP file.
 * @param filename  Output file path.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param channels  3 for RGB, 4 for RGBA.
 * @param image     Row-major interleaved pixel data.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int WebpWrite(const char* filename, int width, int height,
              int channels, unsigned char* image);

#endif
