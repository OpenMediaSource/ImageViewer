#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imagewebp.h"
#include "imagemetareader.h"

// ============================================================================
// WebP I/O via libwebp.
//
// Build: cmake -DWITH_LIBWEBP=ON  (auto-detects system libwebp or submodule)
// ============================================================================

#ifdef HAS_LIBWEBP
#include <webp/decode.h>
#include <webp/encode.h>
#include <webp/demux.h>

int WebpRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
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

    int width = 0, height = 0;
    if (!WebPGetInfo(fileData.data(), fileSize, &width, &height)) {
        LOGE("WebpRead: invalid WebP data in %s", filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    const int channels = 4;
    Image::ImageBuffer buf = Image::ImageBuffer::Alloc(width, height, channels);
    if (!buf.Valid())
        return IMAGE_ERROR_OUT_OF_MEMORY;

    uint8_t* result = WebPDecodeRGBAInto(fileData.data(), fileSize,
                                         buf.data, buf.size,
                                         static_cast<int>(buf.stride));
    if (!result)
        return IMAGE_ERROR_FILE_READ_FAILED;

    out = std::move(buf);
    return IMAGE_ERROR_OK;
}

int WebpReadMetadata(const char* filename, Image::ImageMetadata& out)
{
    if (!filename)
        return IMAGE_ERROR_NULL_POINTER;

    FILE* fp = fopen(filename, "rb");
    if (!fp)
    {
        LOGE("WebpReadMetadata: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }
    fseek(fp, 0, SEEK_END);
    const long fileSize = ftell(fp);
    if (fileSize <= 0)
    {
        fclose(fp);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }
    rewind(fp);
    std::vector<uint8_t> fileData(static_cast<std::size_t>(fileSize));
    const bool readOk =
        fread(fileData.data(), 1, fileData.size(), fp) == fileData.size();
    fclose(fp);
    if (!readOk)
        return IMAGE_ERROR_FILE_READ_FAILED;

    WebPData webpData;
    webpData.bytes = fileData.data();
    webpData.size = fileData.size();

    WebPDemuxer* demux = WebPDemux(&webpData);
    if (!demux)
    {
        LOGE("WebpReadMetadata: invalid WebP data in %s", filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    int result = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    WebPChunkIterator it;
    if (WebPDemuxGetChunk(demux, "EXIF", 1, &it))
    {
        if (it.chunk.bytes && it.chunk.size > 0 &&
            ImageIO::ParseExifTiff(static_cast<const uint8_t*>(it.chunk.bytes),
                                 it.chunk.size, out))
        {
            result = IMAGE_ERROR_OK;
        }
        WebPDemuxReleaseChunkIterator(&it);
    }

    WebPDemuxDelete(demux);
    return result;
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

#else  // !HAS_LIBWEBP 鈥?stubs

int WebpRead(const char*, Image::ImageBuffer&)
{
    LOGE("WebpRead: libwebp not available");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int WebpReadMetadata(const char*, Image::ImageMetadata&)
{
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int WebpWrite(const char*, int, int, int, unsigned char*)
{
    LOGE("WebpWrite: libwebp not available (install libwebp-dev / libwebp)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBWEBP
