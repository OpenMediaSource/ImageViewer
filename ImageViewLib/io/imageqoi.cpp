#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <memory>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imageqoi.h"

// ============================================================================
// QOI (Quite OK Image) decoder 鈥?native implementation.
//
// Spec: https://qoiformat.org/qoi-specification.pdf
//   header: "qoif" | width (u32 BE) | height (u32 BE) | channels (u8) | colorspace (u8)
//   chunks: INDEX / DIFF / LUMA / RUN / RGB / RGBA, terminated by 8-byte marker.
// ============================================================================

namespace {

    const int kQoiHeaderSize = 14;
    const unsigned char kQoiMagic[4] = { 'q', 'o', 'i', 'f' };

    inline uint32_t ReadU32BE(const unsigned char* p)
    {
        return (static_cast<uint32_t>(p[0]) << 24) |
               (static_cast<uint32_t>(p[1]) << 16) |
               (static_cast<uint32_t>(p[2]) << 8)  |
                static_cast<uint32_t>(p[3]);
    }

    inline int QoiHash(int r, int g, int b, int a)
    {
        return (r * 3 + g * 5 + b * 7 + a * 11) % 64;
    }

} // namespace

int QoiRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
    if (!filename) {
        LOGE("QoiRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        LOGE("QoiRead: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }
    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    if (fileSize < kQoiHeaderSize) { fclose(fp); return IMAGE_ERROR_FILE_READ_FAILED; }
    rewind(fp);
    std::vector<unsigned char> data(static_cast<size_t>(fileSize));
    if (fread(data.data(), 1, static_cast<size_t>(fileSize), fp) != static_cast<size_t>(fileSize)) {
        fclose(fp);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }
    fclose(fp);

    if (memcmp(data.data(), kQoiMagic, 4) != 0) {
        LOGE("QoiRead: bad magic in %s", filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    uint32_t w = ReadU32BE(data.data() + 4);
    uint32_t h = ReadU32BE(data.data() + 8);
    uint32_t hdrChannels = data[12];
    if (w == 0 || h == 0 || (hdrChannels != 3 && hdrChannels != 4)) {
        LOGE("QoiRead: invalid header %ux%u ch=%u", w, h, hdrChannels);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    // Guard against overflow of the pixel buffer size.
    const uint64_t pixelCount = static_cast<uint64_t>(w) * static_cast<uint64_t>(h);
    const uint64_t outBytes = pixelCount * hdrChannels;
    if (outBytes > static_cast<uint64_t>(SIZE_MAX) ||
        pixelCount > static_cast<uint64_t>(INT32_MAX)) {
        LOGE("QoiRead: image too large %ux%u", w, h);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    const int width = static_cast<int>(w);
    const int height = static_cast<int>(h);
    const int channels = static_cast<int>(hdrChannels);

    Image::ImageBuffer buf = Image::ImageBuffer::Alloc(width, height, channels);
    if (!buf.Valid())
        return IMAGE_ERROR_OUT_OF_MEMORY;
    unsigned char* image = buf.data;

    unsigned char index[64][4];
    memset(index, 0, sizeof(index));
    unsigned char px[4] = { 0, 0, 0, 255 };

    size_t pos = 0;               // output pixel index
    size_t off = kQoiHeaderSize;  // input byte offset
    int run = 0;
    const size_t total = static_cast<size_t>(pixelCount);

    while (pos < total) {
        if (run > 0) {
            --run;
        } else {
            if (off >= data.size()) return IMAGE_ERROR_FILE_READ_FAILED;
            unsigned char tag = data[off++];
            if (tag == 0xFE) {                       // QOI_OP_RGB
                if (off + 3 > data.size()) return IMAGE_ERROR_FILE_READ_FAILED;
                px[0] = data[off++]; px[1] = data[off++]; px[2] = data[off++];
            } else if (tag == 0xFF) {                // QOI_OP_RGBA
                if (off + 4 > data.size()) return IMAGE_ERROR_FILE_READ_FAILED;
                px[0] = data[off++]; px[1] = data[off++]; px[2] = data[off++]; px[3] = data[off++];
            } else if ((tag & 0xC0) == 0x00) {       // QOI_OP_INDEX
                const unsigned char* ip = index[tag];
                px[0] = ip[0]; px[1] = ip[1]; px[2] = ip[2]; px[3] = ip[3];
            } else if ((tag & 0xC0) == 0x40) {       // QOI_OP_DIFF
                px[0] = static_cast<unsigned char>(px[0] + ((tag >> 4) & 0x03) - 2);
                px[1] = static_cast<unsigned char>(px[1] + ((tag >> 2) & 0x03) - 2);
                px[2] = static_cast<unsigned char>(px[2] + (tag & 0x03) - 2);
            } else if ((tag & 0xC0) == 0x80) {       // QOI_OP_LUMA
                if (off >= data.size()) return IMAGE_ERROR_FILE_READ_FAILED;
                unsigned char b2 = data[off++];
                int dg = (tag & 0x3F) - 32;
                px[0] = static_cast<unsigned char>(px[0] + dg + ((b2 >> 4) & 0x0F) - 8);
                px[1] = static_cast<unsigned char>(px[1] + dg);
                px[2] = static_cast<unsigned char>(px[2] + dg + (b2 & 0x0F) - 8);
            } else {                                 // QOI_OP_RUN
                run = tag & 0x3F;
            }
        }

        unsigned char* dst = image + pos * hdrChannels;
        if (hdrChannels == 4) {
            dst[0] = px[0]; dst[1] = px[1]; dst[2] = px[2]; dst[3] = px[3];
        } else {
            dst[0] = px[0]; dst[1] = px[1]; dst[2] = px[2];
        }
        const int hi = QoiHash(px[0], px[1], px[2], px[3]);
        memcpy(index[hi], px, 4);
        ++pos;
    }

    out = std::move(buf);
    return IMAGE_ERROR_OK;
}

int QoiWrite(const char* filename, int width, int height,
             int channels, const unsigned char* data)
{
    if (!filename || !data) {
        LOGE("QoiWrite: null parameter");
        return IMAGE_ERROR_NULL_POINTER;
    }
    if (width <= 0 || height <= 0) {
        LOGE("QoiWrite: invalid size %dx%d", width, height);
        return IMAGE_ERROR_INVALID_SIZE;
    }
    if (channels != 3 && channels != 4) {
        LOGE("QoiWrite: unsupported channel count %d", channels);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    const uint64_t pixelCount =
        static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
    if (pixelCount == 0 ||
        pixelCount > (static_cast<uint64_t>(SIZE_MAX) - 64) /
                     static_cast<uint64_t>(channels + 1)) {
        LOGE("QoiWrite: image too large %dx%d", width, height);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    std::vector<unsigned char> out;
    out.reserve(kQoiHeaderSize +
                static_cast<size_t>(pixelCount) * (channels + 1) + 8);

    out.push_back('q'); out.push_back('o'); out.push_back('i'); out.push_back('f');
    const auto pushU32BE = [&out](uint32_t value) {
        out.push_back(static_cast<unsigned char>((value >> 24) & 0xFF));
        out.push_back(static_cast<unsigned char>((value >> 16) & 0xFF));
        out.push_back(static_cast<unsigned char>((value >> 8) & 0xFF));
        out.push_back(static_cast<unsigned char>(value & 0xFF));
    };
    pushU32BE(static_cast<uint32_t>(width));
    pushU32BE(static_cast<uint32_t>(height));
    out.push_back(static_cast<unsigned char>(channels));
    out.push_back(0); // sRGB with linear alpha

    unsigned char index[64][4];
    memset(index, 0, sizeof(index));
    unsigned char prev[4] = { 0, 0, 0, 255 };
    int run = 0;

    const unsigned char* p = data;
    for (uint64_t i = 0; i < pixelCount; ++i, p += channels) {
        unsigned char px[4] = { p[0], p[1], p[2], 255 };
        if (channels == 4)
            px[3] = p[3];

        if (memcmp(px, prev, 4) == 0) {
            ++run;
            if (run == 62 || i + 1 == pixelCount) {
                out.push_back(static_cast<unsigned char>(0xC0 | (run - 1)));
                run = 0;
            }
            const int hi = QoiHash(px[0], px[1], px[2], px[3]);
            memcpy(index[hi], px, 4);
            continue;
        }

        if (run > 0) {
            out.push_back(static_cast<unsigned char>(0xC0 | (run - 1)));
            run = 0;
        }

        const int hi = QoiHash(px[0], px[1], px[2], px[3]);
        if (memcmp(index[hi], px, 4) == 0) {
            out.push_back(static_cast<unsigned char>(hi));
        } else {
            const int dr = static_cast<int>(px[0]) - static_cast<int>(prev[0]);
            const int dg = static_cast<int>(px[1]) - static_cast<int>(prev[1]);
            const int db = static_cast<int>(px[2]) - static_cast<int>(prev[2]);
            const bool sameAlpha = (px[3] == prev[3]);

            if (sameAlpha && dr >= -2 && dr <= 1 &&
                dg >= -2 && dg <= 1 && db >= -2 && db <= 1) {
                out.push_back(static_cast<unsigned char>(
                    0x40 | ((dr + 2) << 4) | ((dg + 2) << 2) | (db + 2)));
            } else if (sameAlpha && dg >= -32 && dg <= 31 &&
                       dr - dg >= -8 && dr - dg <= 7 &&
                       db - dg >= -8 && db - dg <= 7) {
                out.push_back(static_cast<unsigned char>(0x80 | (dg + 32)));
                out.push_back(static_cast<unsigned char>(
                    ((dr - dg + 8) << 4) | (db - dg + 8)));
            } else if (channels == 4) {
                out.push_back(0xFF);
                out.push_back(px[0]);
                out.push_back(px[1]);
                out.push_back(px[2]);
                out.push_back(px[3]);
            } else {
                out.push_back(0xFE);
                out.push_back(px[0]);
                out.push_back(px[1]);
                out.push_back(px[2]);
            }
        }

        memcpy(index[hi], px, 4);
        memcpy(prev, px, 4);
    }

    for (int i = 0; i < 7; ++i)
        out.push_back(0);
    out.push_back(1);

    FILE* fp = fopen(filename, "wb");
    if (!fp) {
        LOGE("QoiWrite: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }
    const size_t written = fwrite(out.data(), 1, out.size(), fp);
    const int closeRet = fclose(fp);
    if (written != out.size() || closeRet != 0) {
        LOGE("QoiWrite: write failed for %s", filename);
        return IMAGE_ERROR_FILE_WRITE_FAILED;
    }
    return IMAGE_ERROR_OK;
}
