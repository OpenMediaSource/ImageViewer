#ifndef __IMAGE_QOI_H__
#define __IMAGE_QOI_H__

#include "imagedefines.h"

// ============================================================================
// QOI (Quite OK Image) I/O — native decoder.
//
// QOI is a lossless 8-bit RGB/RGBA format (https://qoiformat.org/).
// This module implements the decoder; encoding is not exposed yet.
// ============================================================================

/**
 * @brief Read a QOI file and decode to raw 8-bit interleaved pixels.
 *
 * Follows the PpmRead/WebpRead buffer management pattern:
 *   - If image is non-NULL on entry, reads into caller's buffer.
 *   - If NULL, allocates internally; lifetime managed by a static shared_ptr.
 *
 * @param filename  Path to the QOI file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] Number of channels (3 for RGB, 4 for RGBA).
 * @param image     [in/out] Pixel buffer (see ownership convention above).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int QoiRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image);

#endif
