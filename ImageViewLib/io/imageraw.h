#ifndef __IMAGE_RAW_FILE_H__
#define __IMAGE_RAW_FILE_H__

#include "imagedefines.h"

// ============================================================================
// Camera RAW image I/O — requires LibRaw (guarded by HAS_LIBRAW).
//
// Decodes RAW files from digital cameras (CR2, NEF, ARW, DNG, etc.) into
// processed 8-bit RGB pixel data using LibRaw's dcraw_process() pipeline.
// ============================================================================

/**
 * @brief Read a camera RAW file and decode to processed 8-bit RGB pixel data.
 *
 * Follows the PpmRead/WebpRead buffer management pattern:
 *   - If image is non-NULL on entry, reads into caller's buffer.
 *   - If NULL, allocates internally; lifetime managed by static shared_ptr.
 *
 * @param filename  Path to the RAW file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] Number of channels (always 3 for RGB).
 * @param image     [in/out] Pixel buffer (see ownership convention above).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int RawRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image);

#endif
