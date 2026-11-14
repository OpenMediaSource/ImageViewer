#ifndef __IMAGE_HDR_H__
#define __IMAGE_HDR_H__

#include "imagedefines.h"
#include "imagebuffer.h"

// ============================================================================
// Radiance RGBE (.hdr) image I/O.
//
// Decodes with stb_image's float loader and renders through the HDR tone
// mapper in process/imagehdrtonemap.h.  The output is 8-bit RGB, matching the
// existing (8-bit only) display path.
// ============================================================================

/**
 * @brief Read a Radiance .hdr file and tone map it to 8-bit RGB.
 *
 * @param filename Path to the .hdr file.
 * @param out      [out] Decoded 8-bit RGB pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int HdrRead(const char* filename, Image::ImageBuffer& out);

#endif
