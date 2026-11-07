#ifndef __IMAGE_DDS_H__
#define __IMAGE_DDS_H__

#include "imagedefines.h"
#include "imagebuffer.h"

// ============================================================================
// DDS (DirectDraw Surface) I/O 鈥?native subset decoder.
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
 * @param filename  Path to the DDS file.
 * @param out       [out] Decoded RGBA pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int DdsRead(const char* filename, Image::ImageBuffer& out);

#endif
