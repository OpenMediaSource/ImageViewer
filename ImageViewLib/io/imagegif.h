#ifndef __IMAGE_GIF_H__
#define __IMAGE_GIF_H__

// ============================================================================
// GIF Image I/O — Public API
// ============================================================================
//
// Standalone GIF89a reader/writer with built-in LZW codec and median-cut
// color quantization.  No external GIF library required.
//
// Read:
//   Decodes the first frame of a GIF87a/GIF89a file.  Supports global and
//   local color tables.  Output is interleaved RGB (3-channel) or RGBA
//   (4-channel, alpha = 255).  The returned buffer is managed internally;
//   the caller must NOT free it.
//
// Write:
//   Accepts RGB or RGBA 8-bit input, quantizes to 256 colors via Median-Cut,
//   LZW-encodes, and writes a GIF89a file with global color table.
//
// Return values follow the project-wide ImageError enum (imagedefines.h):
//   IMAGE_ERROR_OK (0) on success, negative on failure.
// ============================================================================

/**
 * @brief Write pixel data to a GIF file.
 * @param path      Output file path (e.g. "output.gif").
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param channels  3 for RGB, 4 for RGBA. Alpha is ignored (GIF has no alpha).
 * @param data      Row-major interleaved pixel data (width*height*channels bytes).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int GifWrite(const char* path, int width, int height, int channels, unsigned char* data);

/**
 * @brief Read a GIF file and decode to raw pixel data (first frame).
 * @param path      Path to the GIF file.
 * @param width     [out] Image width in pixels.
 * @param height    [out] Image height in pixels.
 * @param channels  [in/out] Desired output: 3 for RGB, 4 for RGBA, 0 for auto (RGB).
 * @param data      [out] Decoded pixel buffer. Managed internally; do NOT free.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int GifRead(const char* path, int& width, int& height, int& channels, unsigned char*& data);

// --- Multi-frame API (used by ImageReader::readFrame) ---

/** @brief Return number of frames in the currently loaded GIF. */
int GifGetFrameCount();

/**
 * @brief Decode a specific frame of the currently loaded GIF.
 * @param index     0-based frame index.
 * @param data      [out] Decoded pixel buffer.
 * @param width     [out] Frame width.
 * @param height    [out] Frame height.
 * @param channels  [out] 3 for RGB, 4 for RGBA.
 * @return IMAGE_ERROR_OK on success.
 */
int GifReadFrame(int index, unsigned char*& data, int& width, int& height, int& channels);

/** @brief Get the display delay of a frame in milliseconds. */
int GifGetFrameDelay(int index);

#endif
