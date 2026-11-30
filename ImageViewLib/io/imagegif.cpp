// ============================================================================
// imagegif.cpp 鈥?GIF89a Reader & Writer (giflib-based)
// ============================================================================
//
// Thin wrapper around the bundled giflib 5.2.1.  All LZW codec and
// color-quantization work is delegated to giflib; this file only maps the
// project-wide Gif* API onto giflib's DGif/EGif entry points.
//
// Read path (slurp mode):
//   DGifOpenFileName + DGifSlurp loads every frame once; frames are decoded
//   on demand by mapping SavedImages[].RasterBits (palette indices) through
//   the per-image (local, or fallback global) color map into RGB/RGBA.
//   Transparent indices (Graphic Control Extension) yield alpha = 0 for RGBA.
//
// Write path:
//   EGifOpenFileName + EGifPutScreenDesc + per-frame GifQuantizeBuffer
//   (GIF-scoped median-cut) + EGifPutImageDesc + EGifPutLine.  Per-frame
//   delay is emitted as a Graphics Control Extension.
// ============================================================================

#include <cstdint>
#include <cstdlib>
#include <vector>
#include <memory>
#include <string>

#include "log.h"
#include "imagedefines.h"
#include "imagegif.h"

#include "gif_lib.h"

// GifQuantizeBuffer lives in giflib's quantize.c but is only declared in
// getarg.h (a CLI-arg helper we intentionally do not include), so redeclare
// it here.
extern "C" {
int GifQuantizeBuffer(unsigned int Width, unsigned int Height, int* ColorMapSize,
                      GifByteType* RedInput, GifByteType* GreenInput,
                      GifByteType* BlueInput, GifByteType* OutputBuffer,
                      GifColorType* OutputColorMap);
}

// ============================================================================
// GifSession 鈥?Read handle (bundles giflib file type + buffer ownership)
// ============================================================================

struct GifSession {
    GifFileType* gif = nullptr;
    // Buffers produced by GifDecodeFrame; owned per-frame for reuse-free API.
    std::vector<std::shared_ptr<void>> frameBufs;

    ~GifSession() {
        if (gif) {
            int err = 0;
            DGifCloseFile(gif, &err);
            gif = nullptr;
        }
        frameBufs.clear();
    }
};

// ============================================================================
// GifWriteCtxImpl 鈥?Write context (bundles giflib file type + canvas)
// ============================================================================

struct GifWriteCtxImpl {
    GifFileType* gif = nullptr;
    int width = 0, height = 0;
    std::string path;
};

// ============================================================================
// Public API 鈥?Read
// ============================================================================

GifHandle GifLoad(const char* path)
{
    if (!path) { LOGE("GifLoad: null path"); return NULL; }

    int err = 0;
    GifFileType* gif = DGifOpenFileName(path, &err);
    if (!gif) {
        LOGE("GifLoad: cannot open %s (%s)", path, GifErrorString(err));
        return NULL;
    }

    if (DGifSlurp(gif) != GIF_OK) {
        LOGE("GifLoad: cannot slurp %s (%s)", path, GifErrorString(gif->Error));
        int c = 0; DGifCloseFile(gif, &c);
        return NULL;
    }

    if (gif->ImageCount <= 0 || gif->SWidth <= 0 || gif->SHeight <= 0) {
        LOGE("GifLoad: invalid dimensions %dx%d, %d frames",
             gif->SWidth, gif->SHeight, gif->ImageCount);
        int c = 0; DGifCloseFile(gif, &c);
        return NULL;
    }

    GifSession* session = new (std::nothrow) GifSession();
    if (!session) {
        int c = 0; DGifCloseFile(gif, &c);
        return NULL;
    }
    session->gif = gif;
    return static_cast<GifHandle>(session);
}

void GifUnload(GifHandle handle)
{
    if (handle) {
        GifSession* session = static_cast<GifSession*>(handle);
        delete session;
    }
}

namespace
{
    void AppendCommentBlocks(const ExtensionBlock* blocks, int count,
                             std::string& out)
    {
        if (!blocks || count <= 0) return;
        for (int i = 0; i < count; ++i)
        {
            const ExtensionBlock& block = blocks[i];
            if (block.Function == COMMENT_EXT_FUNC_CODE &&
                block.Bytes && block.ByteCount > 0)
            {
                out.append(reinterpret_cast<const char*>(block.Bytes),
                           static_cast<std::size_t>(block.ByteCount));
            }
        }
    }
} // namespace

int GifReadMetadata(const char* path, Image::ImageMetadata& out)
{
    if (!path) return IMAGE_ERROR_NULL_POINTER;

    int err = 0;
    GifFileType* gif = DGifOpenFileName(path, &err);
    if (!gif)
    {
        LOGE("GifReadMetadata: cannot open %s (%s)", path, GifErrorString(err));
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    if (DGifSlurp(gif) != GIF_OK)
    {
        LOGE("GifReadMetadata: cannot slurp %s (%s)", path, GifErrorString(gif->Error));
        int c = 0; DGifCloseFile(gif, &c);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    // Comments before the first image live on the file; per-frame comments
    // live on each SavedImage.
    AppendCommentBlocks(gif->ExtensionBlocks, gif->ExtensionBlockCount, out.comment);
    for (int i = 0; i < gif->ImageCount; ++i)
    {
        const SavedImage& img = gif->SavedImages[i];
        AppendCommentBlocks(img.ExtensionBlocks, img.ExtensionBlockCount, out.comment);
    }

    int c = 0;
    DGifCloseFile(gif, &c);
    return out.comment.empty() ? IMAGE_ERROR_FORMAT_NOT_SUPPORTED : IMAGE_ERROR_OK;
}

int GifDecodeFrame(GifHandle handle, int index, Image::ImageBuffer& out,
                   int& channels)
{
    out.Reset();
    if (!handle) {
        LOGE("GifDecodeFrame: null handle");
        return IMAGE_ERROR_NULL_POINTER;
    }
    GifSession* session = static_cast<GifSession*>(handle);
    GifFileType* gif = session->gif;

    if (channels == 0) channels = 3;
    if (channels != 3 && channels != 4) {
        LOGE("GifDecodeFrame: unsupported channels %d (need 3 or 4)", channels);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }
    if (index < 0 || index >= gif->ImageCount) {
        LOGE("GifDecodeFrame: frame %d out of range (count=%d)", index, gif->ImageCount);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    const SavedImage& img = gif->SavedImages[index];
    int fw = img.ImageDesc.Width;
    int fh = img.ImageDesc.Height;

    // Validate frame size and calculate data size with 64-bit arithmetic.
    const int64_t MAX_DIMENSION = 8192;
    const int64_t fw64 = static_cast<int64_t>(fw);
    const int64_t fh64 = static_cast<int64_t>(fh);
    if (fw64 <= 0 || fh64 <= 0 || fw64 > MAX_DIMENSION || fh64 > MAX_DIMENSION)
        return IMAGE_ERROR_INVALID_SIZE;

    int64_t dataSize64 = fw64 * fh64 * static_cast<int64_t>(channels);
    // Compare as unsigned: casting SIZE_MAX (2^64-1) to int64_t yields -1 on
    // 64-bit platforms, which would wrongly reject every valid size.
    if (dataSize64 <= 0 ||
        static_cast<uint64_t>(dataSize64) > static_cast<uint64_t>(SIZE_MAX))
        return IMAGE_ERROR_OUT_OF_MEMORY;

    Image::ImageBuffer pixelBuf = Image::ImageBuffer::Alloc(fw, fh, channels);
    if (!pixelBuf.Valid() || pixelBuf.size < static_cast<size_t>(dataSize64))
        return IMAGE_ERROR_OUT_OF_MEMORY;
    unsigned char* buf = pixelBuf.data;

    // Resolve the color map: local first, fall back to global.
    const ColorMapObject* cmap = img.ImageDesc.ColorMap;
    if (!cmap) cmap = gif->SColorMap;

    // Transparent color index from the Graphic Control Extension.
    int transparent = NO_TRANSPARENT_COLOR;
    GraphicsControlBlock gcb;
    if (DGifSavedExtensionToGCB(gif, index, &gcb) == GIF_OK)
        transparent = gcb.TransparentColor;

    const GifByteType* raster = img.RasterBits;
    size_t numPixels = static_cast<size_t>(fw) * fh;

    if (channels == 3) {
        for (size_t i = 0; i < numPixels; ++i) {
            int ci = raster ? raster[i] : 0;
            unsigned char r = 0, g = 0, b = 0;
            if (cmap && ci >= 0 && ci < cmap->ColorCount) {
                r = cmap->Colors[ci].Red;
                g = cmap->Colors[ci].Green;
                b = cmap->Colors[ci].Blue;
            }
            buf[i * 3]     = r;
            buf[i * 3 + 1] = g;
            buf[i * 3 + 2] = b;
        }
    } else {
        for (size_t i = 0; i < numPixels; ++i) {
            int ci = raster ? raster[i] : 0;
            unsigned char r = 0, g = 0, b = 0, a = 255;
            if (ci == transparent) {
                a = 0;
            } else if (cmap && ci >= 0 && ci < cmap->ColorCount) {
                r = cmap->Colors[ci].Red;
                g = cmap->Colors[ci].Green;
                b = cmap->Colors[ci].Blue;
            }
            buf[i * 4]     = r;
            buf[i * 4 + 1] = g;
            buf[i * 4 + 2] = b;
            buf[i * 4 + 3] = a;
        }
    }

    if (static_cast<size_t>(index) >= session->frameBufs.size())
        session->frameBufs.resize(index + 1);
    session->frameBufs[index] = pixelBuf.owner;
    out = std::move(pixelBuf);
    return IMAGE_ERROR_OK;
}

int GifGetFrameCount(GifHandle handle)
{
    if (!handle) return 0;
    GifSession* session = static_cast<GifSession*>(handle);
    return session->gif->ImageCount;
}

int GifGetFrameDelay(GifHandle handle, int index)
{
    if (!handle) return 0;
    GifSession* session = static_cast<GifSession*>(handle);
    if (index < 0 || index >= session->gif->ImageCount) return 0;
    GraphicsControlBlock gcb;
    if (DGifSavedExtensionToGCB(session->gif, index, &gcb) == GIF_OK)
        return gcb.DelayTime * 10;  // 0.01s units -> ms
    return 0;
}

int GifGetWidth(GifHandle handle)
{
    if (!handle) return 0;
    GifSession* session = static_cast<GifSession*>(handle);
    return session->gif->SWidth;
}

int GifGetHeight(GifHandle handle)
{
    if (!handle) return 0;
    GifSession* session = static_cast<GifSession*>(handle);
    return session->gif->SHeight;
}

// ============================================================================
// Public API 鈥?Write
// ============================================================================

GifWriteCtx GifBeginWrite(const char* path, int width, int height)
{
    if (!path)  { LOGE("GifBeginWrite: null path"); return NULL; }
    if (width <= 0 || height <= 0) {
        LOGE("GifBeginWrite: invalid size %dx%d", width, height);
        return NULL;
    }

    int err = 0;
    GifFileType* gif = EGifOpenFileName(path, false, &err);
    if (!gif) {
        LOGE("GifBeginWrite: cannot create %s (%s)", path, GifErrorString(err));
        return NULL;
    }

    EGifSetGifVersion(gif, true);  // GIF89a

    // Canvas descriptor with no global color table (each frame is local).
    if (EGifPutScreenDesc(gif, width, height, 8, 0, NULL) == GIF_ERROR) {
        LOGE("GifBeginWrite: EGifPutScreenDesc failed");
        int c = 0; EGifCloseFile(gif, &c);
        return NULL;
    }

    GifWriteCtxImpl* ctx = new (std::nothrow) GifWriteCtxImpl();
    if (!ctx) {
        int c = 0; EGifCloseFile(gif, &c);
        return NULL;
    }
    ctx->gif    = gif;
    ctx->width  = width;
    ctx->height = height;
    ctx->path   = path;
    return static_cast<GifWriteCtx>(ctx);
}

int GifAddFrame(GifWriteCtx handle, unsigned char* data,
                int width, int height, int channels, int delayMs)
{
    if (!handle) { LOGE("GifAddFrame: null ctx"); return IMAGE_ERROR_NULL_POINTER; }
    if (!data)   { LOGE("GifAddFrame: null data"); return IMAGE_ERROR_NULL_POINTER; }
    if (width <= 0 || height <= 0) {
        LOGE("GifAddFrame: invalid size %dx%d", width, height);
        return IMAGE_ERROR_INVALID_SIZE;
    }
    if (channels != 3 && channels != 4) {
        LOGE("GifAddFrame: unsupported channels %d (need 3 or 4)", channels);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    GifWriteCtxImpl* ctx = static_cast<GifWriteCtxImpl*>(handle);

    int numPixels = width * height;
    std::vector<GifByteType> red(numPixels), green(numPixels), blue(numPixels);
    if (channels == 4) {
        for (int i = 0; i < numPixels; ++i) {
            red[i]   = data[i * 4];
            green[i] = data[i * 4 + 1];
            blue[i]  = data[i * 4 + 2];
        }
    } else {
        for (int i = 0; i < numPixels; ++i) {
            red[i]   = data[i * 3];
            green[i] = data[i * 3 + 1];
            blue[i]  = data[i * 3 + 2];
        }
    }

    // Quantize to <= 256 colors.
    int colorMapSize = 256;
    std::vector<GifByteType> indices(numPixels);
    std::vector<GifColorType> colors(256);

    if (GifQuantizeBuffer(static_cast<unsigned int>(width),
                          static_cast<unsigned int>(height),
                          &colorMapSize,
                          red.data(), green.data(), blue.data(),
                          indices.data(), colors.data()) == GIF_ERROR) {
        LOGE("GifAddFrame: GifQuantizeBuffer failed");
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    // giflib requires the color map size to be an exact power of two; pad the
    // quantized palette (remaining entries are already zero-initialized).
    int palSize = 2;
    while (palSize < colorMapSize && palSize < 256)
        palSize <<= 1;

    ColorMapObject* cmap = GifMakeMapObject(palSize, colors.data());
    if (!cmap) {
        LOGE("GifAddFrame: GifMakeMapObject failed");
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    // Per-frame delay via Graphic Control Extension.
    if (delayMs > 0) {
        GraphicsControlBlock gcb;
        gcb.DisposalMode     = DISPOSE_DO_NOT;
        gcb.UserInputFlag    = false;
        gcb.DelayTime        = delayMs / 10;   // ms -> 0.01s units
        if (gcb.DelayTime < 2) gcb.DelayTime = 2;
        gcb.TransparentColor = NO_TRANSPARENT_COLOR;

        GifByteType ext[8];
        size_t extLen = EGifGCBToExtension(&gcb, ext);
        if (EGifPutExtension(ctx->gif, GRAPHICS_EXT_FUNC_CODE,
                             static_cast<int>(extLen), ext) == GIF_ERROR) {
            LOGE("GifAddFrame: EGifPutExtension failed");
            GifFreeMapObject(cmap);
            return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
    }

    if (EGifPutImageDesc(ctx->gif, 0, 0, width, height, false, cmap) == GIF_ERROR) {
        LOGE("GifAddFrame: EGifPutImageDesc failed");
        GifFreeMapObject(cmap);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }

    // Raster rows are palette indices.
    for (int y = 0; y < height; ++y) {
        if (EGifPutLine(ctx->gif, &indices[y * width], width) == GIF_ERROR) {
            LOGE("GifAddFrame: EGifPutLine failed");
            GifFreeMapObject(cmap);
            return IMAGE_ERROR_FILE_WRITE_FAILED;
        }
    }

    GifFreeMapObject(cmap);
    return IMAGE_ERROR_OK;
}

int GifEndWrite(GifWriteCtx handle)
{
    if (!handle) {
        LOGE("GifEndWrite: null ctx");
        return IMAGE_ERROR_NULL_POINTER;
    }
    GifWriteCtxImpl* ctx = static_cast<GifWriteCtxImpl*>(handle);

    int err = 0;
    if (EGifCloseFile(ctx->gif, &err) == GIF_ERROR) {
        LOGE("GifEndWrite: EGifCloseFile failed (%s)", GifErrorString(err));
        delete ctx;
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }

    delete ctx;
    return IMAGE_ERROR_OK;
}
