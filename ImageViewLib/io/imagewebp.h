#ifndef __IMAGE_WEBP_H__
#define __IMAGE_WEBP_H__

#include "imagedefines.h"

// ============================================================================
// WebP image I/O — requires libwebp (optional, guarded by HAS_LIBWEBP).
//
// Decode fallback: stb_image already handles WebP in the default path of
// ImageReader::readData, so WebpRead is only needed when HAS_LIBWEBP is
// defined and the user wants libwebp-specific features (lossless, etc.).
//
// Encode: always uses libwebp since stb_image_write does not support WebP.
// ============================================================================

/**
 * @brief Read a WebP file and decode to raw 8-bit RGBA pixel data.
 *
 * Follows the PpmRead buffer management pattern:
 *   - If image is non-NULL on entry, reads into caller's buffer.
 *   - If NULL, allocates internally; lifetime managed by static shared_ptr.
 *
 * @param filename  Path to the WebP file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] Number of channels (always 4 for RGBA).
 * @param image     [in/out] Pixel buffer (see ownership convention above).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int WebpRead(const char* filename, int& width, int& height,
             int& channels, unsigned char*& image);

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
