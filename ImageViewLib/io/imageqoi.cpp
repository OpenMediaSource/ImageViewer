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
// QOI (Quite OK Image) decoder — native implementation.
//
// Spec: https://qoiformat.org/qoi-specification.pdf
//   header: "qoif" | width (u32 BE) | height (u32 BE) | channels (u8) | colorspace (u8)
//   chunks: INDEX / DIFF / LUMA / RUN / RGB / RGBA, terminated by 8-byte marker.
// ============================================================================

namespace {

    const int kQoiHeaderSize = 14;
    const unsigned char kQoiMagic[4] = { 'q', 'o', 'i', 'f' };

    inline uint32_t readU32BE(const unsigned char* p)
    {
        return (static_cast<uint32_t>(p[0]) << 24) |
               (static_cast<uint32_t>(p[1]) << 16) |
               (static_cast<uint32_t>(p[2]) << 8)  |
                static_cast<uint32_t>(p[3]);
    }

    inline int qoiHash(int r, int g, int b, int a)
    {
        return (r * 3 + g * 5 + b * 7 + a * 11) % 64;
    }

} // namespace

int QoiRead(const char* filename, int& width, int& height,
            int& channels, unsigned char*& image)
{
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

    uint32_t w = readU32BE(data.data() + 4);
    uint32_t h = readU32BE(data.data() + 8);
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

    width = static_cast<int>(w);
    height = static_cast<int>(h);
    channels = static_cast<int>(hdrChannels);

    bool localBufOwner = (image == nullptr);
    if (localBufOwner) {
        image = static_cast<unsigned char*>(malloc(static_cast<size_t>(outBytes)));
        if (!image) return IMAGE_ERROR_OUT_OF_MEMORY;
    }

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
            if (off >= data.size()) { if (localBufOwner) { free(image); image = nullptr; } return IMAGE_ERROR_FILE_READ_FAILED; }
            unsigned char tag = data[off++];
            if (tag == 0xFE) {                       // QOI_OP_RGB
                if (off + 3 > data.size()) { if (localBufOwner) { free(image); image = nullptr; } return IMAGE_ERROR_FILE_READ_FAILED; }
                px[0] = data[off++]; px[1] = data[off++]; px[2] = data[off++];
            } else if (tag == 0xFF) {                // QOI_OP_RGBA
                if (off + 4 > data.size()) { if (localBufOwner) { free(image); image = nullptr; } return IMAGE_ERROR_FILE_READ_FAILED; }
                px[0] = data[off++]; px[1] = data[off++]; px[2] = data[off++]; px[3] = data[off++];
            } else if ((tag & 0xC0) == 0x00) {       // QOI_OP_INDEX
                const unsigned char* ip = index[tag];
                px[0] = ip[0]; px[1] = ip[1]; px[2] = ip[2]; px[3] = ip[3];
            } else if ((tag & 0xC0) == 0x40) {       // QOI_OP_DIFF
                px[0] = static_cast<unsigned char>(px[0] + ((tag >> 4) & 0x03) - 2);
                px[1] = static_cast<unsigned char>(px[1] + ((tag >> 2) & 0x03) - 2);
                px[2] = static_cast<unsigned char>(px[2] + (tag & 0x03) - 2);
            } else if ((tag & 0xC0) == 0x80) {       // QOI_OP_LUMA
                if (off >= data.size()) { if (localBufOwner) { free(image); image = nullptr; } return IMAGE_ERROR_FILE_READ_FAILED; }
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
        const int hi = qoiHash(px[0], px[1], px[2], px[3]);
        memcpy(index[hi], px, 4);
        ++pos;
    }

    static std::shared_ptr<unsigned char> qoiBuf = nullptr;
    if (localBufOwner)
        qoiBuf = std::shared_ptr<unsigned char>(image, free);
    return IMAGE_ERROR_OK;
}
