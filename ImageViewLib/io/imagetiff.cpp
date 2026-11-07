#include <cstdio>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imagetiff.h"

#define TinyTIFF_EXPORTS
#include "tinytiffreader.hxx"
#include "tinytiff_tools.hxx"

// ============================================================================
// TiffSession 鈥?Read handle (bundles reader + buffer ownership)
// ============================================================================

struct TiffSession {
    std::string fileName;
    int width = 0, height = 0, channels = 0;
    int frameCount = 0;

    // Stores offset info for each page so we can seek to it quickly.
    // For TinyTIFFReader we can't easily seek, so we re-open and skip.
    // We keep fileName to re-open for each TiffDecode call.

    std::vector<std::shared_ptr<void>> frameBufs;  // per-page buffers

    ~TiffSession() { frameBufs.clear(); }
};

// ============================================================================
// TiffWriteCtxImpl 鈥?Write context
// ============================================================================

struct TiffWriteCtxImpl {
    TinyTIFFWriterFile* tif;
    int width, height, channels;
};

// ============================================================================
// Public API 鈥?Read
// ============================================================================

TiffHandle TiffLoad(const char* path)
{
    if (!path) { LOGE("TiffLoad: null path"); return NULL; }

    TinyTIFFReaderFile* tiffr = TinyTIFFReader_open(path);
    if (!tiffr) {
        LOGE("TiffLoad: cannot open %s", path);
        return NULL;
    }

    TiffSession* session = new (std::nothrow) TiffSession();
    if (!session) {
        TinyTIFFReader_close(tiffr);
        return NULL;
    }

    session->fileName = path;
    session->width    = (int)TinyTIFFReader_getWidth(tiffr);
    session->height   = (int)TinyTIFFReader_getHeight(tiffr);
    session->channels = (int)TinyTIFFReader_getSamplesPerPixel(tiffr);

    if (session->width <= 0 || session->height <= 0 ||
        session->channels <= 0 || session->channels > 4) {
        LOGE("TiffLoad: invalid dimensions %dx%d, ch=%d",
             session->width, session->height, session->channels);
        TinyTIFFReader_close(tiffr);
        delete session;
        return NULL;
    }

    // Count pages by iterating through all IFDs
    session->frameCount = 1;
    while (TinyTIFFReader_readNext(tiffr))
        session->frameCount++;

    TinyTIFFReader_close(tiffr);
    return static_cast<TiffHandle>(session);
}

void TiffUnload(TiffHandle handle)
{
    if (handle) {
        TiffSession* session = static_cast<TiffSession*>(handle);
        delete session;
    }
}

int TiffDecode(TiffHandle handle, int index, Image::ImageBuffer& out)
{
    out.Reset();
    if (!handle) {
        LOGE("TiffDecode: null handle");
        return IMAGE_ERROR_NULL_POINTER;
    }
    TiffSession* session = static_cast<TiffSession*>(handle);

    TinyTIFFReaderFile* tiffr = TinyTIFFReader_open(session->fileName.c_str());
    if (!tiffr) {
        LOGE("TiffDecode: cannot open %s", session->fileName.c_str());
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    // Skip to the requested page
    for (int i = 0; i < index; ++i) {
        if (!TinyTIFFReader_readNext(tiffr)) {
            LOGE("TiffDecode: page %d out of range", index);
            TinyTIFFReader_close(tiffr);
            return IMAGE_ERROR_INVALID_SIZE;
        }
    }

    const int width  = (int)TinyTIFFReader_getWidth(tiffr);
    const int height = (int)TinyTIFFReader_getHeight(tiffr);
    const int channels = (int)TinyTIFFReader_getSamplesPerPixel(tiffr);

    if (width <= 0 || height <= 0 || channels <= 0 || channels > 4) {
        LOGE("TiffDecode: invalid dimensions %dx%d, ch=%d", width, height, channels);
        TinyTIFFReader_close(tiffr);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    uint16_t bitsPerSample = TinyTIFFReader_getBitsPerSample(tiffr, 0);
    if (bitsPerSample != 8) {
        LOGE("TiffDecode: unsupported bit depth %d", bitsPerSample);
        TinyTIFFReader_close(tiffr);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    // 64-bit size math: width*height*channels can wrap in 32-bit int.
    const size_t planeSize = static_cast<size_t>(width) * static_cast<size_t>(height);
    Image::ImageBuffer pixelBuf = Image::ImageBuffer::Alloc(width, height, channels);
    if (!pixelBuf.Valid() || pixelBuf.size < planeSize * static_cast<size_t>(channels)) {
        TinyTIFFReader_close(tiffr);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }
    unsigned char* buf = pixelBuf.data;

    // TinyTIFF hands out one sample plane (w*h bytes) per getSampleData call,
    // regardless of the file's chunky/planar storage 鈥?interleave the planes
    // ourselves so RGB/RGBA pages are truly interleaved as the header promises.
    std::vector<unsigned char> plane(planeSize);
    for (int s = 0; s < channels; ++s) {
        if (!TinyTIFFReader_getSampleData(tiffr, plane.data(), s) ||
            TinyTIFFReader_wasError(tiffr)) {
            LOGE("TiffDecode: read error (sample %d) 鈥?%s", s,
                 TinyTIFFReader_getLastError(tiffr));
            TinyTIFFReader_close(tiffr);
            return IMAGE_ERROR_FILE_READ_FAILED;
        }
        for (size_t i = 0; i < planeSize; ++i)
            buf[i * channels + s] = plane[i];
    }

    TinyTIFFReader_close(tiffr);

    // Track buffer ownership 鈥?auto-frees old buffer for same index
    if (static_cast<size_t>(index) >= session->frameBufs.size())
        session->frameBufs.resize(index + 1);
    session->frameBufs[index] = pixelBuf.owner;

    out = std::move(pixelBuf);
    return IMAGE_ERROR_OK;
}

int TiffGetFrameCount(TiffHandle handle)
{
    if (!handle) return 0;
    TiffSession* session = static_cast<TiffSession*>(handle);
    return session->frameCount;
}

int TiffGetWidth(TiffHandle handle)
{
    if (!handle) return 0;
    TiffSession* session = static_cast<TiffSession*>(handle);
    return session->width;
}

int TiffGetHeight(TiffHandle handle)
{
    if (!handle) return 0;
    TiffSession* session = static_cast<TiffSession*>(handle);
    return session->height;
}

int TiffGetChannels(TiffHandle handle)
{
    if (!handle) return 0;
    TiffSession* session = static_cast<TiffSession*>(handle);
    return session->channels;
}

// ============================================================================
// Public API 鈥?Write
// ============================================================================

TiffWriteCtx TiffBeginWrite(const char* path, int width, int height, int channels)
{
    if (!path) { LOGE("TiffBeginWrite: null path"); return NULL; }
    if (width <= 0 || height <= 0 || channels <= 0) {
        LOGE("TiffBeginWrite: invalid dimensions %dx%d, ch=%d", width, height, channels);
        return NULL;
    }

    enum TinyTIFFWriterSampleInterpretation interp;
    switch (channels) {
    case 1: interp = TinyTIFFWriter_Greyscale; break;
    case 3: interp = TinyTIFFWriter_RGB;       break;
    case 4: interp = TinyTIFFWriter_RGBA;      break;
    default:
        LOGE("TiffBeginWrite: unsupported channels %d", channels);
        return NULL;
    }

    TinyTIFFWriterFile* tif = TinyTIFFWriter_open(
        path, 8, TinyTIFFWriter_UInt, channels, width, height, interp);

    if (!tif) {
        LOGE("TiffBeginWrite: cannot create %s", path);
        return NULL;
    }

    TiffWriteCtxImpl* ctx = new (std::nothrow) TiffWriteCtxImpl();
    if (!ctx) {
        TinyTIFFWriter_close(tif);
        return NULL;
    }
    ctx->tif      = tif;
    ctx->width    = width;
    ctx->height   = height;
    ctx->channels = channels;
    return static_cast<TiffWriteCtx>(ctx);
}

int TiffAddPage(TiffWriteCtx handle, unsigned char* data)
{
    if (!handle) { LOGE("TiffAddPage: null ctx");  return IMAGE_ERROR_NULL_POINTER; }
    if (!data)   { LOGE("TiffAddPage: null data"); return IMAGE_ERROR_NULL_POINTER; }

    TiffWriteCtxImpl* ctx = static_cast<TiffWriteCtxImpl*>(handle);

    int ok = TinyTIFFWriter_writeImage(ctx->tif, data);
    if (!ok || TinyTIFFWriter_wasError(ctx->tif)) {
        LOGE("TiffAddPage: write error 鈥?%s", TinyTIFFWriter_getLastError(ctx->tif));
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }
    return IMAGE_ERROR_OK;
}

int TiffEndWrite(TiffWriteCtx handle)
{
    if (!handle) {
        LOGE("TiffEndWrite: null ctx");
        return IMAGE_ERROR_NULL_POINTER;
    }
    TiffWriteCtxImpl* ctx = static_cast<TiffWriteCtxImpl*>(handle);

    TinyTIFFWriter_close(ctx->tif);
    delete ctx;
    return IMAGE_ERROR_OK;
}
