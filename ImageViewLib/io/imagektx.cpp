#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <memory>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imagektx.h"

// ============================================================================
// KTX 1.1 decoder (uncompressed 2D subset).
//
// Layout:
//   0  identifier (12 bytes): AB 4B 54 58 20 31 31 BB 0D 0A 1A 0A
//   12 endianness            16 glType            20 glTypeSize
//   24 glFormat              28 glInternalFormat  32 glBaseInternalFormat
//   36 pixelWidth            40 pixelHeight       44 pixelDepth
//   48 numArrayElements      52 numFaces          56 numMipmapLevels
//   60 bytesOfKeyValueData
//   64 key/value data, then: imageSize(u32) + pixel data
// ============================================================================

namespace {

    const unsigned char kKtx1Id[12] = {
        0xAB, 'K', 'T', 'X', ' ', '1', '1', 0xBB, 0x0D, 0x0A, 0x1A, 0x0A
    };

    // OpenGL enums
    const uint32_t GL_UNSIGNED_BYTE   = 0x1401;
    const uint32_t GL_RGB             = 0x1907;
    const uint32_t GL_RGBA            = 0x1908;
    const uint32_t GL_BGRA            = 0x80E1;
    const uint32_t GL_RED             = 0x1903;
    const uint32_t GL_LUMINANCE       = 0x1909;
    const uint32_t GL_LUMINANCE_ALPHA = 0x190A;

    inline uint32_t rdU32LE(const unsigned char* p)
    {
        return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
    }

} // namespace

int KtxRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image)
{
    if (!filename) {
        LOGE("KtxRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        LOGE("KtxRead: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }
    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    if (fileSize < 64) { fclose(fp); return IMAGE_ERROR_FILE_READ_FAILED; }
    rewind(fp);
    std::vector<unsigned char> data(static_cast<size_t>(fileSize));
    if (fread(data.data(), 1, static_cast<size_t>(fileSize), fp) != static_cast<size_t>(fileSize)) {
        fclose(fp);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }
    fclose(fp);

    if (memcmp(data.data(), kKtx1Id, 12) != 0) return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;

    uint32_t endianness = rdU32LE(data.data() + 12);
    uint32_t glType     = rdU32LE(data.data() + 16);
    uint32_t glFormat   = rdU32LE(data.data() + 24);
    uint32_t w          = rdU32LE(data.data() + 36);
    uint32_t h          = rdU32LE(data.data() + 40);
    uint32_t depth      = rdU32LE(data.data() + 44);
    uint32_t numArray   = rdU32LE(data.data() + 48);
    uint32_t numFaces   = rdU32LE(data.data() + 52);
    uint32_t numMips    = rdU32LE(data.data() + 56);
    uint32_t kvBytes    = rdU32LE(data.data() + 60);

    if (endianness != 0x04030201u) {
        LOGE("KtxRead: big-endian KTX unsupported in %s", filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }
    if (glType != GL_UNSIGNED_BYTE || glFormat == 0) {
        LOGE("KtxRead: compressed/non-8bit KTX unsupported in %s", filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }
    if (w == 0 || h == 0 || w > 65536 || h > 65536) return IMAGE_ERROR_INVALID_SIZE;
    if (depth > 1 || numArray != 0 || numFaces > 1 || numMips == 0) {
        LOGE("KtxRead: only single 2D surfaces are supported in %s", filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    int srcChannels = 0;
    switch (glFormat) {
    case GL_RGB:             srcChannels = 3; break;
    case GL_RGBA:            srcChannels = 4; break;
    case GL_BGRA:            srcChannels = 4; break;
    case GL_RED:             srcChannels = 1; break;
    case GL_LUMINANCE:       srcChannels = 1; break;
    case GL_LUMINANCE_ALPHA: srcChannels = 2; break;
    default:
        LOGE("KtxRead: unsupported glFormat 0x%X in %s", glFormat, filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    // Locate the image payload (skip key/value data, mip count and imageSize).
    size_t off = 64 + kvBytes;
    if (off + 4 > data.size()) return IMAGE_ERROR_FILE_READ_FAILED;
    uint32_t imageSize = rdU32LE(data.data() + off);
    off += 4;
    const size_t pixelCount = static_cast<size_t>(w) * h;
    if (off + imageSize > data.size()) return IMAGE_ERROR_FILE_READ_FAILED;
    if (pixelCount * static_cast<size_t>(srcChannels) > imageSize) return IMAGE_ERROR_FILE_READ_FAILED;

    const unsigned char* src = data.data() + off;

    // Normalize output to 1, 3 or 4 channels (expand LUMINANCE_ALPHA to RGBA).
    bool localBufOwner = (image == nullptr);

    if (srcChannels == 2) {
        channels = 4;
        const size_t outBytes = pixelCount * 4;
        if (localBufOwner) {
            image = static_cast<unsigned char*>(malloc(outBytes));
            if (!image) return IMAGE_ERROR_OUT_OF_MEMORY;
        }
        for (size_t i = 0; i < pixelCount; ++i) {
            unsigned char l = src[i * 2 + 0];
            unsigned char a = src[i * 2 + 1];
            image[i * 4 + 0] = l;
            image[i * 4 + 1] = l;
            image[i * 4 + 2] = l;
            image[i * 4 + 3] = a;
        }
    } else {
        channels = srcChannels;
        const size_t outBytes = pixelCount * static_cast<size_t>(srcChannels);
        if (localBufOwner) {
            image = static_cast<unsigned char*>(malloc(outBytes));
            if (!image) return IMAGE_ERROR_OUT_OF_MEMORY;
        }
        if (glFormat == GL_BGRA) {
            for (size_t i = 0; i < pixelCount; ++i) {
                image[i * 4 + 0] = src[i * 4 + 2];
                image[i * 4 + 1] = src[i * 4 + 1];
                image[i * 4 + 2] = src[i * 4 + 0];
                image[i * 4 + 3] = src[i * 4 + 3];
            }
        } else {
            memcpy(image, src, outBytes);
        }
    }

    width = static_cast<int>(w);
    height = static_cast<int>(h);

    static std::shared_ptr<unsigned char> ktxBuf = nullptr;
    if (localBufOwner)
        ktxBuf = std::shared_ptr<unsigned char>(image, free);
    return IMAGE_ERROR_OK;
}
