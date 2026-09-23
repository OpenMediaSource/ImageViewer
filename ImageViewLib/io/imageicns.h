#ifndef __IMAGE_ICNS_H__
#define __IMAGE_ICNS_H__

#include "imagedefines.h"

// ============================================================================
// ICNS (Apple Icon Image) I/O — native container parser.
//
// An ICNS file is a container of icon entries. This decoder selects the
// highest-resolution entry that stores a PNG stream and delegates the pixel
// decode to stb_image. Legacy raw entries (is32/il32/it32) and JPEG 2000
// entries are not supported. Output is always 8-bit RGBA.
// ============================================================================

/**
 * @brief Read an ICNS file and decode its largest PNG-backed icon.
 *
 * Buffer ownership follows the PpmRead/WebpRead convention: if image is NULL
 * it is allocated internally (freed when the next IcnsRead runs or at exit);
 * otherwise the caller-provided buffer is filled.
 *
 * @param filename  Path to the ICNS file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] Always 4 (RGBA).
 * @param image     [in/out] Pixel buffer (see ownership convention above).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int IcnsRead(const char* filename, int& width, int& height,
             int& channels, unsigned char*& image);

#endif
