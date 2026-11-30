#ifndef __IMAGE_GIF_H__
#define __IMAGE_GIF_H__

#include "imagebuffer.h"
#include "imagemetadata.h"

// ============================================================================
// GIF Image I/O — Public API (giflib-based)
// ============================================================================
//
// GIF89a reader/writer backed by the bundled giflib 5.2.1 (LZW codec and
// color quantization are provided by giflib).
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
//         Image::ImageBuffer frame;
//         int ch = 3;
//         GifDecodeFrame(h, i, frame, ch);
//         // ... use frame (its owner keeps the pixels alive independently)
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
 * The returned ImageBuffer owns its pixels through the handle's per-frame
 * holder, so it remains valid even after the handle is unloaded.
 *
 * @param handle    From GifLoad().
 * @param index     0-based frame index.
 * @param out       [out] Decoded frame (width/height may differ from canvas).
 * @param channels  [in/out] 3 for RGB, 4 for RGBA, 0 for auto (RGB).
 * @return IMAGE_ERROR_OK on success.
 */
int GifDecodeFrame(GifHandle handle, int index, Image::ImageBuffer& out,
                   int& channels);

/** @brief Number of frames. Returns 0 if handle is NULL. */
int GifGetFrameCount(GifHandle handle);

/** @brief Display delay of a frame in milliseconds. */
int GifGetFrameDelay(GifHandle handle, int index);

/** @brief Canvas width (Logical Screen Descriptor). */
int GifGetWidth(GifHandle handle);

/** @brief Canvas height (Logical Screen Descriptor). */
int GifGetHeight(GifHandle handle);

/**
 * @brief Read the GIF Comment Extension (no pixel decode).
 *
 * Concatenates all COMMENT_EXT_FUNC_CODE extension blocks into
 * ImageMetadata::comment. GIF has no EXIF.
 *
 * @param path  Path to the GIF file.
 * @param out   [out] Metadata (comment).
 * @return IMAGE_ERROR_OK when a comment is found, otherwise a negative code.
 */
int GifReadMetadata(const char* path, Image::ImageMetadata& out);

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
