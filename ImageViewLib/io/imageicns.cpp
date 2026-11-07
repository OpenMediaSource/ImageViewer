#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <memory>
#include <vector>
#include "log.h"
#include "imagedefines.h"
#include "imageicns.h"
#include "stb_image.h"

// ============================================================================
// ICNS decoder.
//
// Layout:
//   header : "icns" | totalLength (u32 BE)
//   entry  : type (4 bytes) | length (u32 BE, includes the 8-byte header) | data
//
// PNG-bearing entries commonly use: ic07/ic08/ic09/ic10/ic11/ic12/ic13/ic14
// and icp4/icp5/icp6. We simply scan for any entry whose payload is a PNG
// stream and keep the one with the highest pixel count.
// ============================================================================

namespace {

    inline uint32_t RdU32BE(const unsigned char* p)
    {
        return (static_cast<uint32_t>(p[0]) << 24) |
               (static_cast<uint32_t>(p[1]) << 16) |
               (static_cast<uint32_t>(p[2]) << 8)  |
                static_cast<uint32_t>(p[3]);
    }

} // namespace

int IcnsRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
    if (!filename) {
        LOGE("IcnsRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        LOGE("IcnsRead: cannot open %s", filename);
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }
    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    if (fileSize < 8) { fclose(fp); return IMAGE_ERROR_FILE_READ_FAILED; }
    rewind(fp);
    std::vector<unsigned char> data(static_cast<size_t>(fileSize));
    if (fread(data.data(), 1, static_cast<size_t>(fileSize), fp) != static_cast<size_t>(fileSize)) {
        fclose(fp);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }
    fclose(fp);

    if (memcmp(data.data(), "icns", 4) != 0) return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;

    stbi_uc* best = nullptr;
    int bestW = 0, bestH = 0;

    size_t off = 8;
    while (off + 8 <= data.size()) {
        uint32_t entryLen = RdU32BE(data.data() + off + 4);
        if (entryLen < 8 || off + entryLen > data.size()) break;
        const unsigned char* payload = data.data() + off + 8;
        const size_t payloadLen = entryLen - 8;

        if (payloadLen >= 8 && payload[0] == 0x89 && payload[1] == 'P' &&
            payload[2] == 'N' && payload[3] == 'G') {
            int sw = 0, sh = 0, sc = 0;
            stbi_uc* decoded = stbi_load_from_memory(payload, static_cast<int>(payloadLen),
                                                     &sw, &sh, &sc, 4);
            if (decoded) {
                if (static_cast<long long>(sw) * sh > static_cast<long long>(bestW) * bestH) {
                    if (best)
                        stbi_image_free(best);
                    best = decoded;
                    bestW = sw; bestH = sh;
                } else {
                    stbi_image_free(decoded);
                }
            }
        }
        off += entryLen;
    }

    if (!best || bestW <= 0 || bestH <= 0) {
        LOGE("IcnsRead: no decodable PNG entry in %s", filename);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    std::shared_ptr<void> owner(best, [](void* p) {
        stbi_image_free(p);
    });
    Image::ImageBuffer buf = Image::ImageBuffer::Wrap(
        best, static_cast<size_t>(bestW) * bestH * 4,
        bestW, bestH, 4, 0, std::move(owner));
    if (!buf.Valid())
        return IMAGE_ERROR_INVALID_SIZE;

    out = std::move(buf);
    return IMAGE_ERROR_OK;
}
