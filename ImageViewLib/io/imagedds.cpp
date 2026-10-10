#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <memory>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imagedds.h"

// ============================================================================
// DDS decoder — uncompressed RGB(A)/luminance + DXT1/DXT3/DXT5 (BC1/2/3).
//
// Header offsets (after the 4-byte "DDS " magic):
//   8  dwFlags          12 dwHeight        16 dwWidth        20 dwPitchOrLinearSize
//   28 dwMipMapCount    76 DDS_PIXELFORMAT (32 bytes)
//       +0 dwSize  +4 dwFlags  +8 dwFourCC  +12 dwRGBBitCount
//       +16 R mask +20 G mask  +24 B mask   +28 A mask
//   128 pixel data
// ============================================================================

namespace {

    inline uint32_t RdU32LE(const unsigned char* p)
    {
        return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
    }

    inline void Expand565(uint16_t c, unsigned char rgb[3])
    {
        unsigned r = (c >> 11) & 0x1F;
        unsigned g = (c >> 5) & 0x3F;
        unsigned b = c & 0x1F;
        rgb[0] = static_cast<unsigned char>((r << 3) | (r >> 2));
        rgb[1] = static_cast<unsigned char>((g << 2) | (g >> 4));
        rgb[2] = static_cast<unsigned char>((b << 3) | (b >> 2));
    }

    // Color interpolation block shared by BC1/2/3. `allowPunchthrough` enables
    // the c0<=c1 mode where palette entry 3 is transparent black (BC1 only).
    void DecodeColorBlock(const unsigned char* b, bool allowPunchthrough,
                          bool& index3Transparent, unsigned char colors[4][4])
    {
        uint16_t c0 = static_cast<uint16_t>(b[0] | (b[1] << 8));
        uint16_t c1 = static_cast<uint16_t>(b[2] | (b[3] << 8));
        Expand565(c0, colors[0]);
        Expand565(c1, colors[1]);
        colors[0][3] = colors[1][3] = 255;

        if (allowPunchthrough && c0 <= c1) {
            for (int k = 0; k < 3; ++k)
                colors[2][k] = static_cast<unsigned char>((colors[0][k] + colors[1][k]) / 2);
            colors[2][3] = 255;
            colors[3][0] = colors[3][1] = colors[3][2] = 0;
            colors[3][3] = 0;
            index3Transparent = true;
        } else {
            for (int k = 0; k < 3; ++k) {
                colors[2][k] = static_cast<unsigned char>((2 * colors[0][k] + colors[1][k]) / 3);
                colors[3][k] = static_cast<unsigned char>((colors[0][k] + 2 * colors[1][k]) / 3);
            }
            colors[2][3] = colors[3][3] = 255;
            index3Transparent = false;
        }
    }

    void decodeBC1(const unsigned char* b, unsigned char* dst, int stride,
                   int w, int h, int bx, int by)
    {
        bool t3 = false;
        unsigned char colors[4][4];
        DecodeColorBlock(b, true, t3, colors);
        const uint32_t idx = RdU32LE(b + 4);
        for (int py = 0; py < 4; ++py) {
            int y = by + py; if (y >= h) break;
            for (int px = 0; px < 4; ++px) {
                int x = bx + px; if (x >= w) break;
                int p = py * 4 + px;
                const unsigned char* c = colors[(idx >> (2 * p)) & 3];
                unsigned char* o = dst + static_cast<size_t>(y) * stride + static_cast<size_t>(x) * 4;
                o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = c[3];
            }
        }
    }

    void decodeBC2(const unsigned char* b, unsigned char* dst, int stride,
                   int w, int h, int bx, int by)
    {
        bool t3 = false;
        unsigned char colors[4][4];
        DecodeColorBlock(b + 8, false, t3, colors);   // DXT3 color is always 4-color
        const uint32_t idx = RdU32LE(b + 12);
        uint64_t alphaBits = 0;
        for (int i = 0; i < 8; ++i) alphaBits |= static_cast<uint64_t>(b[i]) << (8 * i);
        for (int py = 0; py < 4; ++py) {
            int y = by + py; if (y >= h) break;
            for (int px = 0; px < 4; ++px) {
                int x = bx + px; if (x >= w) break;
                int p = py * 4 + px;
                const unsigned char* c = colors[(idx >> (2 * p)) & 3];
                unsigned a = static_cast<unsigned>((alphaBits >> (4 * p)) & 0x0F) * 17u;
                unsigned char* o = dst + static_cast<size_t>(y) * stride + static_cast<size_t>(x) * 4;
                o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = static_cast<unsigned char>(a);
            }
        }
    }

    void decodeBC3(const unsigned char* b, unsigned char* dst, int stride,
                   int w, int h, int bx, int by)
    {
        bool t3 = false;
        unsigned char colors[4][4];
        DecodeColorBlock(b + 8, false, t3, colors);   // DXT5 color is always 4-color
        const uint32_t idx = RdU32LE(b + 12);

        unsigned char a0 = b[0], a1 = b[1];
        unsigned char alphas[8];
        alphas[0] = a0;
        alphas[1] = a1;
        if (a0 > a1) {
            for (int i = 1; i <= 6; ++i)
                alphas[i + 1] = static_cast<unsigned char>(((7 - i) * a0 + i * a1) / 7);
        } else {
            for (int i = 1; i <= 4; ++i)
                alphas[i + 1] = static_cast<unsigned char>(((5 - i) * a0 + i * a1) / 5);
            alphas[6] = 0;
            alphas[7] = 255;
        }
        uint64_t alphaBits = 0;
        for (int i = 0; i < 6; ++i) alphaBits |= static_cast<uint64_t>(b[2 + i]) << (8 * i);

        for (int py = 0; py < 4; ++py) {
            int y = by + py; if (y >= h) break;
            for (int px = 0; px < 4; ++px) {
                int x = bx + px; if (x >= w) break;
                int p = py * 4 + px;
                const unsigned char* c = colors[(idx >> (2 * p)) & 3];
                unsigned ai = static_cast<unsigned>((alphaBits >> (3 * p)) & 0x07);
                unsigned char* o = dst + static_cast<size_t>(y) * stride + static_cast<size_t>(x) * 4;
                o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = alphas[ai];
            }
        }
    }

    inline int MaskShift(uint32_t m)
    {
        int s = 0;
        while (m && !(m & 1u)) { m >>= 1; ++s; }
        return s;
    }
    inline int MaskBits(uint32_t m)
    {
        int c = 0;
        while (m) { c += static_cast<int>(m & 1u); m >>= 1; }
        return c;
    }
    inline unsigned char maskValue(uint32_t px, uint32_t mask)
    {
        int bits = MaskBits(mask);
        if (bits <= 0) return 0;
        if (bits > 16) bits = 16;
        int sh = MaskShift(mask);
        uint32_t maxv = (1u << bits) - 1u;
        uint32_t v = (px >> sh) & maxv;
        if (bits == 8) return static_cast<unsigned char>(v);
        return static_cast<unsigned char>((v * 255u + maxv / 2u) / maxv);
    }

} // namespace

int DdsRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image)
{
    if (!filename) {
        LOGE("DdsRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        LOGE("DdsRead: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }
    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    if (fileSize < 128) { fclose(fp); return IMAGE_ERROR_FILE_READ_FAILED; }
    rewind(fp);
    std::vector<unsigned char> data(static_cast<size_t>(fileSize));
    if (fread(data.data(), 1, static_cast<size_t>(fileSize), fp) != static_cast<size_t>(fileSize)) {
        fclose(fp);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }
    fclose(fp);

    if (memcmp(data.data(), "DDS ", 4) != 0) return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;

    uint32_t w = RdU32LE(data.data() + 16);
    uint32_t h = RdU32LE(data.data() + 12);
    if (w == 0 || h == 0 || w > 65536 || h > 65536) return IMAGE_ERROR_INVALID_SIZE;

    const unsigned char* ddspf = data.data() + 76;
    uint32_t bitCount = RdU32LE(ddspf + 12);
    uint32_t rmask = RdU32LE(ddspf + 16);
    uint32_t gmask = RdU32LE(ddspf + 20);
    uint32_t bmask = RdU32LE(ddspf + 24);
    uint32_t amask = RdU32LE(ddspf + 28);

    const unsigned char* src = data.data() + 128;
    const size_t avail = data.size() - 128;
    const size_t stride = static_cast<size_t>(w) * 4;
    const size_t outBytes = stride * h;

    bool localBufOwner = (image == nullptr);
    if (localBufOwner) {
        image = static_cast<unsigned char*>(malloc(outBytes));
        if (!image) return IMAGE_ERROR_OUT_OF_MEMORY;
    }
    memset(image, 0, outBytes);
    channels = 4;

    auto fail = [&](int code) -> int {
        if (localBufOwner) { free(image); image = nullptr; }
        return code;
    };

    bool dxt1 = memcmp(ddspf + 8, "DXT1", 4) == 0;
    bool dxt3 = memcmp(ddspf + 8, "DXT3", 4) == 0;
    bool dxt5 = memcmp(ddspf + 8, "DXT5", 4) == 0;
    bool hasFourCC = RdU32LE(ddspf + 8) != 0;

    if (dxt1 || dxt3 || dxt5) {
        const size_t blockBytes = dxt1 ? 8 : 16;
        const int bxCount = (static_cast<int>(w) + 3) / 4;
        const int byCount = (static_cast<int>(h) + 3) / 4;
        const size_t need = static_cast<size_t>(bxCount) * byCount * blockBytes;
        if (need > avail) return fail(IMAGE_ERROR_FILE_READ_FAILED);

        size_t o = 0;
        for (int by = 0; by < byCount; ++by) {
            for (int bx = 0; bx < bxCount; ++bx, o += blockBytes) {
                const unsigned char* blk = src + o;
                if (dxt1) decodeBC1(blk, image, static_cast<int>(stride), static_cast<int>(w), static_cast<int>(h), bx * 4, by * 4);
                else if (dxt3) decodeBC2(blk, image, static_cast<int>(stride), static_cast<int>(w), static_cast<int>(h), bx * 4, by * 4);
                else decodeBC3(blk, image, static_cast<int>(stride), static_cast<int>(w), static_cast<int>(h), bx * 4, by * 4);
            }
        }
    } else if (hasFourCC) {
        LOGE("DdsRead: unsupported FourCC in %s", filename);
        return fail(IMAGE_ERROR_FORMAT_NOT_SUPPORTED);
    } else {
        // Uncompressed: derive bytes-per-pixel from the masks/bit count.
        size_t bpp = bitCount / 8;
        if (bpp == 0 || bpp > 4) return fail(IMAGE_ERROR_FORMAT_NOT_SUPPORTED);
        if (w * h * bpp > avail) return fail(IMAGE_ERROR_FILE_READ_FAILED);

        uint32_t bShift = static_cast<uint32_t>(MaskShift(bmask));
        uint32_t gShift = static_cast<uint32_t>(MaskShift(gmask));
        uint32_t rShift = static_cast<uint32_t>(MaskShift(rmask));
        uint32_t aShift = static_cast<uint32_t>(MaskShift(amask));

        for (uint32_t y = 0; y < h; ++y) {
            const unsigned char* row = src + static_cast<size_t>(y) * w * bpp;
            unsigned char* orow = image + static_cast<size_t>(y) * stride;
            for (uint32_t x = 0; x < w; ++x) {
                uint32_t px = 0;
                memcpy(&px, row + static_cast<size_t>(x) * bpp, bpp);
                unsigned char* o = orow + static_cast<size_t>(x) * 4;
                if (bpp == 1) {
                    // 8-bit luminance
                    o[0] = o[1] = o[2] = static_cast<unsigned char>(px & 0xFF);
                    o[3] = 255;
                } else {
                    o[0] = maskValue(px >> rShift, rmask >> rShift);
                    o[1] = maskValue(px >> gShift, gmask >> gShift);
                    o[2] = maskValue(px >> bShift, bmask >> bShift);
                    o[3] = (amask != 0) ? maskValue(px >> aShift, amask >> aShift) : 255;
                }
            }
        }
    }

    width = static_cast<int>(w);
    height = static_cast<int>(h);

    static std::shared_ptr<unsigned char> ddsBuf = nullptr;
    if (localBufOwner)
        ddsBuf = std::shared_ptr<unsigned char>(image, free);
    return IMAGE_ERROR_OK;
}
