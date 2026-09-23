#ifndef __IMAGE_DDS_H__
#define __IMAGE_DDS_H__

#include "imagedefines.h"

// ============================================================================
// DDS (DirectDraw Surface) I/O — native subset decoder.
//
// Supported: single 2D surface, top mip level.
//   - Uncompressed 8/24/32-bit RGB(A) / luminance (channel masks honored)
//   - DXT1 (BC1), DXT3 (BC2), DXT5 (BC3) block compression
// Unsupported (returns IMAGE_ERROR_FORMAT_NOT_SUPPORTED):
//   DX10 header, BC6H/BC7, ATI/3Dc, cube maps, volume textures.
// Output is always 8-bit RGBA.
// ============================================================================

/**
 * @brief Read a DDS file and decode the first 2D surface.
 *
 * Buffer ownership follows the PpmRead/WebpRead convention: if image is NULL
 * it is allocated internally (freed when the next DdsRead runs or at exit);
 * otherwise the caller-provided buffer is filled.
 *
 * @param filename  Path to the DDS file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] Always 4 (RGBA).
 * @param image     [in/out] Pixel buffer (see ownership convention above).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int DdsRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image);

#endif
