#ifndef __IMAGE_ICO_H__
#define __IMAGE_ICO_H__

#include "imagedefines.h"

// ============================================================================
// ICO / CUR (Windows icon / cursor) I/O — native decoder.
//
// An ICO/CUR file is a directory of entries; each entry holds either a PNG
// image or a BMP "DIB" (BITMAPINFOHEADER) with an AND transparency mask.
// PNG entries are delegated to stb_image; DIB entries are decoded natively.
// Output is always 8-bit RGBA.
// ============================================================================

/**
 * @brief Read an ICO or CUR file and decode the best (largest / 32bpp) entry.
 *
 * Buffer ownership follows the PpmRead/WebpRead convention: if image is NULL
 * it is allocated internally (freed when the next IcoRead runs or at exit);
 * otherwise the caller-provided buffer is filled.
 *
 * @param filename  Path to the ICO/CUR file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] Always 4 (RGBA).
 * @param image     [in/out] Pixel buffer (see ownership convention above).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int IcoRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image);

#endif
