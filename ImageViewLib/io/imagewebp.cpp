#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imagewebp.h"

// ============================================================================
// WebP I/O via libwebp.
//
// Build: cmake -DWITH_LIBWEBP=ON  (auto-detects system libwebp or submodule)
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

    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        LOGE("WebpRead: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }
    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    if (fileSize <= 0) { fclose(fp); return IMAGE_ERROR_FILE_READ_FAILED; }
    rewind(fp);
    std::vector<uint8_t> fileData(fileSize);
    if (fread(fileData.data(), 1, fileSize, fp) != (size_t)fileSize) {
        fclose(fp);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }
    fclose(fp);

    if (!WebPGetInfo(fileData.data(), fileSize, &width, &height)) {
        LOGE("WebpRead: invalid WebP data in %s", filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }
    channels = 4;

    bool localBufOwner = (image == nullptr);
    if (localBufOwner) {
        image = (unsigned char*)malloc(width * height * 4);
        if (!image) return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    int stride = width * 4;
    uint8_t* result = WebPDecodeRGBAInto(fileData.data(), fileSize,
                                          image, width * height * 4, stride);
    if (!result) {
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
    if (!filename || !image) return IMAGE_ERROR_NULL_POINTER;
    if (width <= 0 || height <= 0) return IMAGE_ERROR_INVALID_SIZE;

    uint8_t* outData = nullptr;
    size_t outSize = 0;
    const float quality = 80.0f;

    if (channels == 3)
        outSize = WebPEncodeRGB(image, width, height, width * 3, quality, &outData);
    else if (channels == 4)
        outSize = WebPEncodeRGBA(image, width, height, width * 4, quality, &outData);
    else
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;

    if (!outData || outSize == 0) return IMAGE_ERROR_FILE_WRITE_FAILED;

    FILE* fp = fopen(filename, "wb");
    if (!fp) { WebPFree(outData); return IMAGE_ERROR_FILE_OPEN_FAILED; }

    size_t written = fwrite(outData, 1, outSize, fp);
    fclose(fp);
    WebPFree(outData);

    return (written == outSize) ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_WRITE_FAILED;
}

#else  // !HAS_LIBWEBP — stubs

int WebpRead(const char*, int&, int&, int&, unsigned char*&)
{
    LOGE("WebpRead: libwebp not available");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int WebpWrite(const char*, int, int, int, unsigned char*)
{
    LOGE("WebpWrite: libwebp not available (install libwebp-dev / libwebp)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBWEBP
