#ifndef _IMAGE_TIFF_H_
#define _IMAGE_TIFF_H_

// ============================================================================
// TIFF image I/O — wrapper around TinyTIFFReader/TinyTIFFWriter.
//
// Supported: 8-bit grayscale, RGB, and RGBA (1, 3, or 4 samples per pixel).
// Unsupported: palette images, multi-page TIFF, >8 bits per sample.
//
// Return values use the project-wide ImageError enum (imagedefines.h):
//   IMAGE_ERROR_OK (0) on success, negative code on failure.
// ============================================================================

/**
 * @brief Read a TIFF file and decode to raw 8-bit pixel data.
 * @param filename  Path to the TIFF file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [out] Number of channels (1, 3, or 4).
 * @param image     [out] Pointer to decoded pixel buffer (malloc'd).
 *                        Caller must NOT free; lifetime managed by caller via
 *                        the returned shared_ptr.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int TiffRead(const char* filename, int& width, int& height,
             int& channels, unsigned char*& image);

/**
 * @brief Write raw 8-bit pixel data to a TIFF file.
 * @param filename  Output file path.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param channels  1 (grayscale), 3 (RGB), or 4 (RGBA).
 * @param image     Row-major interleaved pixel data.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int TiffWrite(const char* filename, int width, int height,
              int channels, unsigned char* image);

// --- Multi-frame API (used by ImageReader::readFrame) ---

/** @brief Return number of pages in a multi-page TIFF file. */
int TiffGetFrameCount(const char* filename);

/**
 * @brief Decode a specific page of a multi-page TIFF.
 * @param filename  Path to the TIFF file.
 * @param index     0-based page index.
 * @param width     [out] Page width.
 * @param height    [out] Page height.
 * @param channels  [out] Number of channels.
 * @param image     [out] Decoded pixel buffer.
 * @return IMAGE_ERROR_OK on success.
 */
int TiffReadFrame(const char* filename, int index, int& width, int& height,
                  int& channels, unsigned char*& image);

#endif
