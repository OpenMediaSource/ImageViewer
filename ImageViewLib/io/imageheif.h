#ifndef __IMAGE_HEIF_H__
#define __IMAGE_HEIF_H__

#include "imagedefines.h"

// ============================================================================
// HEIF / AVIF image I/O — requires libheif (optional, guarded by HAS_LIBHEIF).
//
// libheif 1.15+ supports both HEIF and AVIF through a unified API.
// ============================================================================

/**
 * @brief Read a HEIF or AVIF file and decode to raw 8-bit RGBA pixel data.
 *
 * Follows the PpmRead buffer management pattern:
 *   - If image is non-NULL on entry, reads into caller's buffer.
 *   - If NULL, allocates internally; lifetime managed by static shared_ptr.
 *
 * @param filename  Path to the HEIF/AVIF file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] Number of channels (always 4 for RGBA).
 * @param image     [in/out] Pixel buffer (see ownership convention above).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int HeifRead(const char* filename, int& width, int& height,
             int& channels, unsigned char*& image);

/**
 * @brief Write raw 8-bit pixel data to a HEIF file.
 * @param filename  Output file path.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param channels  3 for RGB, 4 for RGBA.
 * @param image     Row-major interleaved pixel data.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int HeifWrite(const char* filename, int width, int height,
              int channels, unsigned char* image);

#endif
