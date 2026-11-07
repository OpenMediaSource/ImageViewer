#ifndef __IMAGE_QOI_H__
#define __IMAGE_QOI_H__

#include "imagedefines.h"
#include "imagebuffer.h"

// ============================================================================
// QOI (Quite OK Image) I/O 鈥?native decoder.
//
// QOI is a lossless 8-bit RGB/RGBA format (https://qoiformat.org/).
// This module implements the decoder; encoding is not exposed yet.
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

#endif
