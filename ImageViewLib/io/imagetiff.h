#ifndef _IMAGE_TIFF_H_
#define _IMAGE_TIFF_H_

// ============================================================================
// TIFF Image I/O — Public API (redesigned)
// ============================================================================
//
// Wrapper around TinyTIFFReader / TinyTIFFWriter.
// Supported: 8-bit grayscale, RGB, RGBA (1, 3, or 4 samples per pixel).
//
// Limitation: TinyTIFF only reads UNCOMPRESSED, UNTILED TIFFs. Compressed
// (LZW/Deflate/PackBits/JPEG), tiled, palette, 16-/32-bit and float TIFFs are
// rejected by the reader ("compression/tiled not supported") and the load
// fails. The writer always emits uncompressed strip-based TIFFs.
//
// ---- Read (handle-based, reentrant) ----
//   TiffLoad()      → open file, scan page count (NO pixel decoding yet)
//   TiffDecode()    → decode a specific page on demand
//   TiffGetFrameCount / TiffGetWidth / TiffGetHeight / TiffGetChannels → query
//   TiffUnload()    → release all resources
//
//   Example:
//     TiffHandle h = TiffLoad("multi.tif");
//     for (int i = 0; i < TiffGetFrameCount(h); ++i) {
//         unsigned char* data;
//         int w, h, ch = 0;
//         TiffDecode(h, i, data, w, h, ch);
//         // ... use data (valid until next TiffDecode or TiffUnload)
//     }
//     TiffUnload(h);
//
// ---- Write (multi-page capable) ----
//   TiffBeginWrite() → open file, write header
//   TiffAddPage()    → append one page (repeat as needed)
//   TiffEndWrite()   → close file
//
//   Example:
//     TiffWriteCtx w = TiffBeginWrite("out.tif", 640, 480, 3);
//     TiffAddPage(w, frame0);
//     TiffAddPage(w, frame1);
//     TiffEndWrite(w);
//
// Return values follow the project-wide ImageError enum (imagedefines.h):
//   IMAGE_ERROR_OK (0) on success, negative on failure.
// ============================================================================

/** Opaque handle for a loaded TIFF file. Created by TiffLoad(). */
typedef void* TiffHandle;

/** Opaque write context for building a TIFF file. Created by TiffBeginWrite(). */
typedef void* TiffWriteCtx;

// ========================================================================
//  Read API
// ========================================================================

/**
 * @brief Open a TIFF file and scan all page metadata.
 *        No pixel decoding happens — use TiffDecode() on demand.
 * @param path  Path to the TIFF file.
 * @return Handle on success, NULL on failure.
 */
TiffHandle TiffLoad(const char* path);

/**
 * @brief Release a read handle and all associated pixel buffers.
 *        Safe to call with NULL (no-op).
 */
void TiffUnload(TiffHandle handle);

/**
 * @brief Decode a specific page into raw 8-bit interleaved pixel data.
 *
 * The returned buffer is owned by the handle and valid until the next
 * TiffDecode() call on the same handle, or until TiffUnload().
 *
 * @param handle    From TiffLoad().
 * @param index     0-based page index.
 * @param data      [out] Decoded pixel buffer. Do NOT free.
 * @param width     [out] Page width.
 * @param height    [out] Page height.
 * @param channels  [out] Number of channels (1, 3, or 4).
 * @return IMAGE_ERROR_OK on success.
 */
int TiffDecode(TiffHandle handle, int index, unsigned char*& data,
               int& width, int& height, int& channels);

/** @brief Number of pages. Returns 0 if handle is NULL. */
int TiffGetFrameCount(TiffHandle handle);

/** @brief Width of the first page. */
int TiffGetWidth(TiffHandle handle);

/** @brief Height of the first page. */
int TiffGetHeight(TiffHandle handle);

/** @brief Channels (1, 3, 4) of the first page. */
int TiffGetChannels(TiffHandle handle);

// ========================================================================
//  Write API
// ========================================================================

/**
 * @brief Begin writing a TIFF file (single or multi-page).
 *
 * Opens the file and writes the TIFF header.
 * Pages are appended via TiffAddPage().  Call TiffEndWrite() to finish.
 *
 * @param path      Output file path.
 * @param width     Page width.
 * @param height    Page height.
 * @param channels  1 (grayscale), 3 (RGB), or 4 (RGBA).
 * @return Write context on success, NULL on failure.
 */
TiffWriteCtx TiffBeginWrite(const char* path, int width, int height, int channels);

/**
 * @brief Append one page to a TIFF being written.
 *
 * @param ctx   From TiffBeginWrite().
 * @param data  Row-major interleaved pixel data (width*height*channels bytes).
 * @return IMAGE_ERROR_OK on success.
 */
int TiffAddPage(TiffWriteCtx ctx, unsigned char* data);

/**
 * @brief Finalize and close the TIFF file.
 *
 * Frees the write context. The context must not be used after this call.
 *
 * @param ctx  From TiffBeginWrite().
 * @return IMAGE_ERROR_OK on success.
 */
int TiffEndWrite(TiffWriteCtx ctx);

#endif
