#ifndef __IMAGE_ICO_H__
#define __IMAGE_ICO_H__

#include "imagedefines.h"
#include "imagebuffer.h"

// ============================================================================
// ICO / CUR (Windows icon / cursor) I/O 鈥?native decoder.
//
// An ICO/CUR file is a directory of entries; each entry holds either a PNG
// image or a BMP "DIB" (BITMAPINFOHEADER) with an AND transparency mask.
// PNG entries are delegated to stb_image; DIB entries are decoded natively.
// Output is always 8-bit RGBA.
// ============================================================================

/**
 * @brief Read an ICO or CUR file and decode the best (largest / 32bpp) entry.
 *
 * @param filename  Path to the ICO/CUR file.
 * @param out       [out] Decoded RGBA pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int IcoRead(const char* filename, Image::ImageBuffer& out);

#endif
