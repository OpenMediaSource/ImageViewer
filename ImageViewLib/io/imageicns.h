#ifndef __IMAGE_ICNS_H__
#define __IMAGE_ICNS_H__

#include "imagedefines.h"
#include "imagebuffer.h"

// ============================================================================
// ICNS (Apple Icon Image) I/O 鈥?native container parser.
//
// An ICNS file is a container of icon entries. This decoder selects the
// highest-resolution entry that stores a PNG stream and delegates the pixel
// decode to stb_image. Legacy raw entries (is32/il32/it32) and JPEG 2000
// entries are not supported. Output is always 8-bit RGBA.
// ============================================================================

/**
 * @brief Read an ICNS file and decode its largest PNG-backed icon.
 *
 * @param filename  Path to the ICNS file.
 * @param out       [out] Decoded RGBA pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int IcnsRead(const char* filename, Image::ImageBuffer& out);

#endif
