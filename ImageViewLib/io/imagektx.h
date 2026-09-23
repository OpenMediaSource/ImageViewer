#ifndef __IMAGE_KTX_H__
#define __IMAGE_KTX_H__

#include "imagedefines.h"

// ============================================================================
// KTX (Khronos Texture) I/O — native subset decoder.
//
// Supported: KTX 1.1, single 2D surface, top mip level, uncompressed 8-bit
// data with format GL_RGB / GL_RGBA / GL_BGRA / GL_RED / GL_LUMINANCE /
// GL_LUMINANCE_ALPHA. Compressed internal formats and KTX2 are not supported.
// ============================================================================

/**
 * @brief Read a KTX 1.1 file and decode the first 2D surface.
 *
 * Buffer ownership follows the PpmRead/WebpRead convention: if image is NULL
 * it is allocated internally (freed when the next KtxRead runs or at exit);
 * otherwise the caller-provided buffer is filled.
 *
 * @param filename  Path to the KTX file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] 1, 3 or 4 depending on the source format.
 * @param image     [in/out] Pixel buffer (see ownership convention above).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int KtxRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image);

#endif
