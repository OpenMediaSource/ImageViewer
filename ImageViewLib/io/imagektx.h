#ifndef __IMAGE_KTX_H__
#define __IMAGE_KTX_H__

#include "imagedefines.h"
#include "imagebuffer.h"

// ============================================================================
// KTX (Khronos Texture) I/O 鈥?native subset decoder.
//
// Supported: KTX 1.1, single 2D surface, top mip level, uncompressed 8-bit
// data with format GL_RGB / GL_RGBA / GL_BGRA / GL_RED / GL_LUMINANCE /
// GL_LUMINANCE_ALPHA. Compressed internal formats and KTX2 are not supported.
// ============================================================================

/**
 * @brief Read a KTX 1.1 file and decode the first 2D surface.
 *
 * @param filename  Path to the KTX file.
 * @param out       [out] Decoded pixels (1, 3 or 4 channels).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int KtxRead(const char* filename, Image::ImageBuffer& out);

#endif
