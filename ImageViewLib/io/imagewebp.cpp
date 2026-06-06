#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imagewebp.h"

// ============================================================================
// WebP I/O — stb_image fallback for decode, libwebp for encode.
//
// Decode: stb_image already handles WebP in ImageReader::readData's default
// path, so this module focuses on encode using libwebp when available.
// When HAS_LIBWEBP is defined, both read and write use libwebp for full
// feature support (lossless, quality control).
// ============================================================================

#ifdef HAS_LIBWEBP
#include <webp/decode.h>
#include <webp/encode.h>

int WebpRead(const char* filename, int& width, int& height,
             int& channels, unsigned char*& image)
{
    if (!filename) {
        LOGE("WebpRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    // Read entire file into memory
    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        LOGE("WebpRead: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }
    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    if (fileSize <= 0) {
        LOGE("WebpRead: empty file %s", filename);
        fclose(fp);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }
    rewind(fp);
    std::vector<uint8_t> fileData(fileSize);
    if (fread(fileData.data(), 1, fileSize, fp) != (size_t)fileSize) {
        LOGE("WebpRead: read failed %s", filename);
        fclose(fp);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }
    fclose(fp);

    // Validate WebP header
    if (!WebPGetInfo(fileData.data(), fileSize, &width, &height)) {
        LOGE("WebpRead: invalid WebP data in %s", filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    channels = 4;  // WebP always decodes to RGBA

    // Buffer management: PpmRead pattern
    bool localBufOwner = (image == nullptr);
    if (localBufOwner) {
        image = (unsigned char*)malloc(width * height * 4);
        if (!image) {
            LOGE("WebpRead: malloc failed");
            return IMAGE_ERROR_OUT_OF_MEMORY;
        }
    }

    // Decode into pre-allocated buffer
    int stride = width * 4;
    uint8_t* result = WebPDecodeRGBAInto(fileData.data(), fileSize,
                                          image, width * height * 4, stride);
    if (!result) {
        LOGE("WebpRead: decode failed for %s", filename);
        if (localBufOwner) { free(image); image = nullptr; }
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    static std::shared_ptr<unsigned char> webpBuf = nullptr;
    if (localBufOwner)
        webpBuf = std::shared_ptr<unsigned char>(image, free);
    return IMAGE_ERROR_OK;
}

int WebpWrite(const char* filename, int width, int height,
              int channels, unsigned char* image)
{
    if (!filename || !image) {
        LOGE("WebpWrite: null parameter");
        return IMAGE_ERROR_NULL_POINTER;
    }
    if (width <= 0 || height <= 0) {
        LOGE("WebpWrite: invalid dimensions %dx%d", width, height);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    uint8_t* outData = nullptr;
    size_t outSize = 0;

    // Quality 80 (0 = worst, 100 = best)
    const float quality = 80.0f;

    if (channels == 3) {
        outSize = WebPEncodeRGB(image, width, height, width * 3, quality, &outData);
    } else if (channels == 4) {
        outSize = WebPEncodeRGBA(image, width, height, width * 4, quality, &outData);
    } else {
        LOGE("WebpWrite: unsupported channels %d", channels);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    if (!outData || outSize == 0) {
        LOGE("WebpWrite: encode failed for %s", filename);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }

    FILE* fp = fopen(filename, "wb");
    if (!fp) {
        LOGE("WebpWrite: cannot create %s", filename);
        WebPFree(outData);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    size_t written = fwrite(outData, 1, outSize, fp);
    fclose(fp);
    WebPFree(outData);

    if (written != outSize) {
        LOGE("WebpWrite: write incomplete for %s", filename);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }

    return IMAGE_ERROR_OK;
}

#else  // !HAS_LIBWEBP — stub implementations

int WebpRead(const char*, int&, int&, int&, unsigned char*&)
{
    LOGE("WebpRead: libwebp not available (rebuild with HAS_LIBWEBP)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int WebpWrite(const char*, int, int, int, unsigned char*)
{
    LOGE("WebpWrite: libwebp not available (rebuild with HAS_LIBWEBP)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBWEBP
