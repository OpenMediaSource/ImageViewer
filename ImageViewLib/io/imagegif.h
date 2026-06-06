#ifndef __IMAGE_GIF_H__
#define __IMAGE_GIF_H__

// ============================================================================
// GIF Image I/O — Public API (redesigned)
// ============================================================================
//
// Standalone GIF89a reader/writer with built-in LZW codec and median-cut
// color quantization.  No external GIF library required.
//
// ---- Read (handle-based, reentrant) ----
//   GifLoad()     → open file, scan frame metadata (NO pixel decoding yet)
//   GifDecodeFrame() → decode a specific frame on demand
//   GifGetFrameCount / GifGetFrameDelay / GifGetWidth / GifGetHeight → query
//   GifUnload()   → release all resources
//
//   Example:
//     GifHandle h = GifLoad("anim.gif");
//     for (int i = 0; i < GifGetFrameCount(h); ++i) {
//         unsigned char* data;
//         int w, h, ch = 3;
//         GifDecodeFrame(h, i, data, w, h, ch);
//         // ... use data (valid until next GifDecodeFrame or GifUnload)
//     }
//     GifUnload(h);
//
// ---- Write (multi-frame capable) ----
//   GifBeginWrite()  → open file, write header + screen descriptor
//   GifAddFrame()    → quantize + encode + append one frame (repeat as needed)
//   GifEndWrite()    → write trailer, close file
//
//   Example:
//     GifWriteCtx w = GifBeginWrite("out.gif", 640, 480);
//     GifAddFrame(w, frame0, 640, 480, 3, 100);   // 100ms delay
//     GifAddFrame(w, frame1, 640, 480, 3, 100);
//     GifEndWrite(w);
//
// Return values follow the project-wide ImageError enum (imagedefines.h):
//   IMAGE_ERROR_OK (0) on success, negative on failure.
// ============================================================================

/** Opaque handle for a loaded GIF file. Created by GifLoad(). */
typedef void* GifHandle;

/** Opaque write context for building a GIF file. Created by GifBeginWrite(). */
typedef void* GifWriteCtx;

// ========================================================================
//  Read API
// ========================================================================

/**
 * @brief Open a GIF file and scan all frame metadata.
 *        No pixel decoding happens — use GifDecodeFrame() on demand.
 * @param path  Path to the GIF file.
 * @return Handle on success, NULL on failure.
 */
GifHandle GifLoad(const char* path);

/**
 * @brief Release a read handle and all associated pixel buffers.
 *        Safe to call with NULL (no-op).
 */
void GifUnload(GifHandle handle);

/**
 * @brief Decode a specific frame into interleaved RGB/RGBA.
 *
 * The returned buffer is owned by the handle and valid until the next
 * GifDecodeFrame() call on the same handle, or until GifUnload().
 *
 * @param handle    From GifLoad().
 * @param index     0-based frame index.
 * @param data      [out] Decoded pixel buffer. Do NOT free.
 * @param width     [out] Frame width (may differ from canvas for sub-frames).
 * @param height    [out] Frame height.
 * @param channels  [in/out] 3 for RGB, 4 for RGBA, 0 for auto (RGB).
 * @return IMAGE_ERROR_OK on success.
 */
int GifDecodeFrame(GifHandle handle, int index, unsigned char*& data,
                   int& width, int& height, int& channels);

/** @brief Number of frames. Returns 0 if handle is NULL. */
int GifGetFrameCount(GifHandle handle);

/** @brief Display delay of a frame in milliseconds. */
int GifGetFrameDelay(GifHandle handle, int index);

/** @brief Canvas width (Logical Screen Descriptor). */
int GifGetWidth(GifHandle handle);

/** @brief Canvas height (Logical Screen Descriptor). */
int GifGetHeight(GifHandle handle);

// ========================================================================
//  Write API
// ========================================================================

/**
 * @brief Begin writing a GIF file (single or multi-frame).
 *
 * Writes the GIF header and Logical Screen Descriptor.
 * Frames are appended via GifAddFrame().  Call GifEndWrite() to finish.
 *
 * @param path    Output file path.
 * @param width   Canvas width.
 * @param height  Canvas height.
 * @return Write context on success, NULL on failure.
 */
GifWriteCtx GifBeginWrite(const char* path, int width, int height);

/**
 * @brief Append one frame to a GIF being written.
 *
 * Quantizes the input to ≤256 colors, LZW-encodes, and appends the
 * Image Descriptor + local color table + LZW data block.
 *
 * @param ctx       From GifBeginWrite().
 * @param data      Row-major interleaved pixels (RGB or RGBA).
 * @param width     Frame width.
 * @param height    Frame height.
 * @param channels  3 for RGB, 4 for RGBA (alpha ignored).
 * @param delayMs   Display delay in milliseconds (0 = no delay).
 * @return IMAGE_ERROR_OK on success.
 */
int GifAddFrame(GifWriteCtx ctx, unsigned char* data,
                int width, int height, int channels, int delayMs);

/**
 * @brief Finalize and close the GIF file.
 *
 * Writes the trailer and frees the write context. The context pointer
 * must not be used after this call.
 *
 * @param ctx  From GifBeginWrite().
 * @return IMAGE_ERROR_OK on success.
 */
int GifEndWrite(GifWriteCtx ctx);

#endif
