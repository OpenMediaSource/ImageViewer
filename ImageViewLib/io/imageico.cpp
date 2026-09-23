#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <memory>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imageico.h"
#include "stb_image.h"

// ============================================================================
// ICO / CUR decoder.
//
// Layout:
//   ICONDIR        : reserved(u16) type(u16: 1=ICO, 2=CUR) count(u16)
//   ICONDIRENTRY[] : width(u8) height(u8) colors(u8) reserved(u8)
//                    planes(u16) bitCount(u16) bytesInRes(u32) offset(u32)
//   entry data     : PNG stream, or BITMAPINFOHEADER + palette + XOR + AND
// ============================================================================

namespace {

    inline uint16_t rdU16(const unsigned char* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
    inline uint32_t rdU32(const unsigned char* p)
    {
        return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
    }
    inline int32_t rdS32(const unsigned char* p) { return static_cast<int32_t>(rdU32(p)); }

    // Decode a BITMAPINFOHEADER-based (DIB) icon entry into RGBA.
    bool decodeDib(const unsigned char* d, size_t len,
                   int& outW, int& outH, std::vector<unsigned char>& rgba)
    {
        if (len < 40) return false;

        uint32_t biSize = rdU32(d);
        if (biSize < 40 || biSize > len) return false;
        int32_t biWidth = rdS32(d + 4);
        int32_t biHeight = rdS32(d + 8);
        uint16_t biBitCount = rdU16(d + 14);
        uint32_t biCompression = rdU32(d + 16);
        uint32_t biClrUsed = rdU32(d + 32);

        if (biCompression != 0 /*BI_RGB*/) return false;
        if (biWidth <= 0 || biHeight == 0) return false;

        const int w = static_cast<int>(biWidth);
        const int h = static_cast<int>(biHeight) / 2; // height covers XOR + AND
        if (h <= 0) return false;

        const uint16_t bpp = biBitCount;
        if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32) return false;

        // Palette (only for indexed formats).
        const unsigned char* palette = d + biSize;
        size_t paletteBytes = 0;
        if (bpp <= 8) {
            uint32_t colors = (biClrUsed != 0) ? biClrUsed : (1u << bpp);
            paletteBytes = static_cast<size_t>(colors) * 4;
            if (biSize + paletteBytes > len) return false;
        }

        const size_t xorStride = ((static_cast<size_t>(w) * bpp + 31) / 32) * 4;
        const size_t xorBytes = xorStride * static_cast<size_t>(h);
        const size_t andStride = ((static_cast<size_t>(w) + 31) / 32) * 4;
        const size_t andBytes = andStride * static_cast<size_t>(h);

        const size_t xorStart = biSize + paletteBytes;
        if (xorStart + xorBytes > len) return false;
        const size_t andStart = xorStart + xorBytes;
        const bool hasMask = (andStart + andBytes <= len);

        outW = w;
        outH = h;
        rgba.assign(static_cast<size_t>(w) * h * 4, 0);

        for (int y = 0; y < h; ++y) {
            const unsigned char* src = d + xorStart + xorStride * static_cast<size_t>(h - 1 - y); // bottom-up
            const unsigned char* mask = hasMask
                ? d + andStart + andStride * static_cast<size_t>(h - 1 - y)
                : nullptr;
            unsigned char* dst = rgba.data() + static_cast<size_t>(y) * w * 4;

            for (int x = 0; x < w; ++x) {
                unsigned char r = 0, g = 0, b = 0, a = 255;
                switch (bpp) {
                case 32: {
                    const unsigned char* p = src + static_cast<size_t>(x) * 4;
                    b = p[0]; g = p[1]; r = p[2]; a = p[3];
                    break;
                }
                case 24: {
                    const unsigned char* p = src + static_cast<size_t>(x) * 3;
                    b = p[0]; g = p[1]; r = p[2];
                    break;
                }
                case 8: {
                    unsigned idx = src[x];
                    const unsigned char* p = palette + static_cast<size_t>(idx) * 4;
                    b = p[0]; g = p[1]; r = p[2];
                    break;
                }
                case 4: {
                    unsigned byte = src[x / 2];
                    unsigned idx = (x % 2 == 0) ? (byte >> 4) : (byte & 0x0F);
                    const unsigned char* p = palette + static_cast<size_t>(idx) * 4;
                    b = p[0]; g = p[1]; r = p[2];
                    break;
                }
                case 1: {
                    unsigned byte = src[x / 8];
                    unsigned idx = (byte >> (7 - (x % 8))) & 1u;
                    const unsigned char* p = palette + static_cast<size_t>(idx) * 4;
                    b = p[0]; g = p[1]; r = p[2];
                    break;
                }
                default:
                    return false;
                }

                // AND mask bit 1 => fully transparent (applies to <32bpp).
                if (bpp != 32 && mask) {
                    unsigned mbit = (mask[x / 8] >> (7 - (x % 8))) & 1u;
                    if (mbit) a = 0;
                }

                dst[static_cast<size_t>(x) * 4 + 0] = r;
                dst[static_cast<size_t>(x) * 4 + 1] = g;
                dst[static_cast<size_t>(x) * 4 + 2] = b;
                dst[static_cast<size_t>(x) * 4 + 3] = a;
            }
        }
        return true;
    }

} // namespace

int IcoRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image)
{
    if (!filename) {
        LOGE("IcoRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        LOGE("IcoRead: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }
    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    if (fileSize < 6) { fclose(fp); return IMAGE_ERROR_FILE_READ_FAILED; }
    rewind(fp);
    std::vector<unsigned char> data(static_cast<size_t>(fileSize));
    if (fread(data.data(), 1, static_cast<size_t>(fileSize), fp) != static_cast<size_t>(fileSize)) {
        fclose(fp);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }
    fclose(fp);

    if (data[0] != 0x00 || data[1] != 0x00) return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    uint16_t type = rdU16(data.data() + 2);
    if (type != 1 && type != 2) return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    uint16_t count = rdU16(data.data() + 4);
    if (count == 0 || static_cast<size_t>(6) + static_cast<size_t>(count) * 16 > data.size())
        return IMAGE_ERROR_FILE_READ_FAILED;

    // Pick the best entry: largest pixel area, tie-broken by bit depth.
    int best = -1;
    int bestArea = -1;
    int bestBpp = -1;
    for (uint16_t i = 0; i < count; ++i) {
        const unsigned char* e = data.data() + 6 + static_cast<size_t>(i) * 16;
        int ew = e[0] == 0 ? 256 : e[0];
        int eh = e[1] == 0 ? 256 : e[1];
        int ebpp = rdU16(e + 6);
        int area = ew * eh;
        if (area > bestArea || (area == bestArea && ebpp > bestBpp)) {
            best = i; bestArea = area; bestBpp = ebpp;
        }
    }
    if (best < 0) return IMAGE_ERROR_FILE_READ_FAILED;

    const unsigned char* e = data.data() + 6 + static_cast<size_t>(best) * 16;
    uint32_t bytesInRes = rdU32(e + 8);
    uint32_t offset = rdU32(e + 12);
    if (static_cast<size_t>(offset) + bytesInRes > data.size() || bytesInRes == 0)
        return IMAGE_ERROR_FILE_READ_FAILED;

    const unsigned char* entry = data.data() + offset;
    std::vector<unsigned char> rgba;
    int outW = 0, outH = 0;

    // PNG-compressed entry (signature 0x89 'P' 'N' 'G').
    if (bytesInRes >= 8 && entry[0] == 0x89 && entry[1] == 'P' && entry[2] == 'N' && entry[3] == 'G') {
        int sw = 0, sh = 0, sc = 0;
        stbi_uc* decoded = stbi_load_from_memory(entry, static_cast<int>(bytesInRes), &sw, &sh, &sc, 4);
        if (!decoded) {
            LOGE("IcoRead: PNG entry decode failed in %s", filename);
            return IMAGE_ERROR_FILE_READ_FAILED;
        }
        outW = sw; outH = sh;
        rgba.assign(decoded, decoded + static_cast<size_t>(sw) * sh * 4);
        stbi_image_free(decoded);
    } else {
        if (!decodeDib(entry, bytesInRes, outW, outH, rgba)) {
            LOGE("IcoRead: unsupported DIB entry in %s", filename);
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }
    }

    const size_t outBytes = static_cast<size_t>(outW) * outH * 4;
    bool localBufOwner = (image == nullptr);
    if (localBufOwner) {
        image = static_cast<unsigned char*>(malloc(outBytes));
        if (!image) return IMAGE_ERROR_OUT_OF_MEMORY;
    }
    memcpy(image, rgba.data(), outBytes);
    width = outW;
    height = outH;
    channels = 4;

    static std::shared_ptr<unsigned char> icoBuf = nullptr;
    if (localBufOwner)
        icoBuf = std::shared_ptr<unsigned char>(image, free);
    return IMAGE_ERROR_OK;
}
