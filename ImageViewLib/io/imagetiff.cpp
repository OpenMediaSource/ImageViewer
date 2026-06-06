#include <cstdio>
#include <cstdint>
#include <cstring>
#include <memory>
#include "log.h"
#include "imagedefines.h"

#define TinyTIFF_EXPORTS
#include "imagetiff/tinytiffreader.hxx"
#include "imagetiff/tinytiff_tools.hxx"

int TiffRead(const char* filename, int& width, int& height,
             int& channels, unsigned char*& image)
{
    if (!filename) {
        LOGE("TiffRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    TinyTIFFReaderFile* tiffr = TinyTIFFReader_open(filename);
    if (!tiffr) {
        LOGE("TiffRead: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    width    = (int)TinyTIFFReader_getWidth(tiffr);
    height   = (int)TinyTIFFReader_getHeight(tiffr);
    channels = (int)TinyTIFFReader_getSamplesPerPixel(tiffr);

    if (width <= 0 || height <= 0 || channels <= 0 || channels > 4) {
        LOGE("TiffRead: invalid dimensions %dx%d, ch=%d", width, height, channels);
        TinyTIFFReader_close(tiffr);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    uint16_t bitsPerSample = TinyTIFFReader_getBitsPerSample(tiffr, 0);
    if (bitsPerSample != 8) {
        LOGE("TiffRead: unsupported bit depth %d", bitsPerSample);
        TinyTIFFReader_close(tiffr);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    uint32_t dataSize = width * height * channels;
    bool localBufOwner = (image == nullptr);
    if (localBufOwner)
    {
        image = (unsigned char*)malloc(dataSize);
        if (!image) {
            LOGE("TiffRead: malloc failed");
            TinyTIFFReader_close(tiffr);
            return IMAGE_ERROR_OUT_OF_MEMORY;
        }
    }

    // Read data BEFORE creating shared_ptr.  If the read fails we free
    // only internally-allocated buffers; caller-owned buffers are untouched.
    int ok = TinyTIFFReader_getSampleData(tiffr, image, 0);
    if (!ok || TinyTIFFReader_wasError(tiffr)) {
        LOGE("TiffRead: read error — %s", TinyTIFFReader_getLastError(tiffr));
        TinyTIFFReader_close(tiffr);
        if (localBufOwner) { free(image); image = nullptr; }
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    TinyTIFFReader_close(tiffr);

    // Transfer ownership on success — the caller gets a raw pointer while
    // tiffBuf guarantees lifetime until the next TiffRead or exit.
    static std::shared_ptr<unsigned char> tiffBuf = nullptr;
    if (localBufOwner)
        tiffBuf = std::shared_ptr<unsigned char>(image, free);
    return IMAGE_ERROR_OK;
}

int TiffWrite(const char* filename, int width, int height,
              int channels, unsigned char* image)
{
    if (!filename || !image) {
        LOGE("TiffWrite: null parameter");
        return IMAGE_ERROR_NULL_POINTER;
    }
    if (width <= 0 || height <= 0 || channels <= 0) {
        LOGE("TiffWrite: invalid dimensions");
        return IMAGE_ERROR_INVALID_SIZE;
    }

    enum TinyTIFFWriterSampleInterpretation interp;
    switch (channels) {
    case 1: interp = TinyTIFFWriter_Greyscale; break;
    case 3: interp = TinyTIFFWriter_RGB;       break;
    case 4: interp = TinyTIFFWriter_RGBA;      break;
    default:
        LOGE("TiffWrite: unsupported channels %d", channels);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    TinyTIFFWriterFile* tif = TinyTIFFWriter_open(
        filename, 8, TinyTIFFWriter_UInt, channels, width, height, interp);

    if (!tif) {
        LOGE("TiffWrite: cannot create %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    int ok = TinyTIFFWriter_writeImage(tif, image);
    if (!ok || TinyTIFFWriter_wasError(tif)) {
        LOGE("TiffWrite: write error — %s", TinyTIFFWriter_getLastError(tif));
        TinyTIFFWriter_close(tif);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }

    TinyTIFFWriter_close(tif);
    return IMAGE_ERROR_OK;
}

// ============================================================================
// Multi-page TIFF support
// ============================================================================

int TiffGetFrameCount(const char* filename)
{
    if (!filename) return 0;

    TinyTIFFReaderFile* tiffr = TinyTIFFReader_open(filename);
    if (!tiffr) return 0;

    int count = 0;
    do {
        count++;
    } while (TinyTIFFReader_readNext(tiffr));

    TinyTIFFReader_close(tiffr);
    return count;
}

int TiffReadFrame(const char* filename, int index, int& width, int& height,
                  int& channels, unsigned char*& image)
{
    if (!filename) {
        LOGE("TiffReadFrame: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    TinyTIFFReaderFile* tiffr = TinyTIFFReader_open(filename);
    if (!tiffr) {
        LOGE("TiffReadFrame: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    // Skip to the requested IFD
    for (int i = 0; i < index; ++i) {
        if (!TinyTIFFReader_readNext(tiffr)) {
            LOGE("TiffReadFrame: frame %d out of range", index);
            TinyTIFFReader_close(tiffr);
            return IMAGE_ERROR_INVALID_SIZE;
        }
    }

    width    = (int)TinyTIFFReader_getWidth(tiffr);
    height   = (int)TinyTIFFReader_getHeight(tiffr);
    channels = (int)TinyTIFFReader_getSamplesPerPixel(tiffr);

    if (width <= 0 || height <= 0 || channels <= 0 || channels > 4) {
        TinyTIFFReader_close(tiffr);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    uint32_t dataSize = width * height * channels;
    image = (unsigned char*)malloc(dataSize);
    if (!image) {
        TinyTIFFReader_close(tiffr);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    int ok = TinyTIFFReader_getSampleData(tiffr, image, 0);
    if (!ok || TinyTIFFReader_wasError(tiffr)) {
        LOGE("TiffReadFrame: read error — %s", TinyTIFFReader_getLastError(tiffr));
        free(image); image = nullptr;
        TinyTIFFReader_close(tiffr);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    TinyTIFFReader_close(tiffr);
    return IMAGE_ERROR_OK;
}
