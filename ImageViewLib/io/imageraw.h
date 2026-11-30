#ifndef __IMAGE_RAW_FILE_H__
#define __IMAGE_RAW_FILE_H__

#include "imagedefines.h"
#include "imagebuffer.h"
#include "imagemetadata.h"

// ============================================================================
// Camera RAW image I/O 鈥?requires LibRaw (guarded by HAS_LIBRAW).
//
// Decodes RAW files from digital cameras (CR2, NEF, ARW, DNG, etc.) into
// processed 8-bit RGB pixel data using LibRaw's dcraw_process() pipeline.
// ============================================================================

/**
 * @brief Read a camera RAW file and decode to processed 8-bit RGB pixel data.
 *
 * Decodes into a new ImageBuffer owning the LibRaw bitmap (always 3-channel
 * RGB).  The buffer remains valid independently of subsequent decodes.
 *
 * @param filename  Path to the RAW file.
 * @param out       [out] Decoded RGB pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int RawRead(const char* filename, Image::ImageBuffer& out);

/**
 * @brief Read camera metadata (make/model/exposure/GPS/lens) from a RAW file.
 *
 * Only opens the file (no pixel unpack / demosaic), so it is cheap relative
 * to a decode. Returns IMAGE_ERROR_OK on success.
 */
int RawReadMetadata(const char* filename, Image::ImageMetadata& out);

#endif
