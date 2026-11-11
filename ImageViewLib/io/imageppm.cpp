#include <stdio.h>
#include <string>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <memory>
#include <vector>
#include <algorithm>
#include <assert.h>
#include "log.h"
#include "imageppm.h"
#include "imagedefines.h"

// ===================================================================
// PPM format: P1/P4=PBM, P2/P5=PGM, P3/P6=PPM
// ===================================================================

// Skip a line: read until newline or EOF
static void SkipLine(FILE* fp) {
    int c;
    while ((c = fgetc(fp)) != EOF && c != '\n') { }
}

// Read next non-comment token from PPM header
static std::string ReadPpmToken(FILE* fp) {
    std::string token;
    int c;
    while ((c = fgetc(fp)) != EOF) {
        if (c == '#') { SkipLine(fp); }
        else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') { token.push_back((char)c); break; }
    }
    if (c == EOF) return token;
    while ((c = fgetc(fp)) != EOF) {
        if (c == '#') { SkipLine(fp); }
        else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { break; }
        else { token.push_back((char)c); }
    }
    return token;
}

static bool ParseIntToken(const std::string& token, int& value) {
    if (token.empty()) return false;
    char* end = nullptr;
    long v = strtol(token.c_str(), &end, 10);
    if (end == token.c_str() || *end != '\0') return false;
    if (v < 0 || v > INT32_MAX) return false;
    value = (int)v;
    return true;
}

static ImageError ReadAsciiPixels(FILE* fp, unsigned char* image,
                                   int pixelCount, int bytesPerPixel, int maxVal) {
    int c, channel = 0, pixelIdx = 0;
    std::string numStr;
    while (pixelIdx < pixelCount && (c = fgetc(fp)) != EOF) {
        if (c == '#') { SkipLine(fp); continue; }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (!numStr.empty()) {
                int val;
                if (!ParseIntToken(numStr, val)) { return IMAGE_ERROR_FILE_READ_FAILED; }
                if (maxVal > 0 && maxVal != 255) val = (val * 255) / maxVal;
                if (val > 255) val = 255; if (val < 0) val = 0;
                image[pixelIdx * bytesPerPixel + channel] = (unsigned char)val;
                channel++; if (channel >= bytesPerPixel) { channel = 0; pixelIdx++; }
                numStr.clear();
            }
        } else { numStr.push_back((char)c); }
    }
    if (!numStr.empty() && pixelIdx < pixelCount) {
        int val; if (ParseIntToken(numStr, val)) {
            if (maxVal > 0 && maxVal != 255) val = (val * 255) / maxVal;
            if (val > 255) val = 255; if (val < 0) val = 0;
            image[pixelIdx * bytesPerPixel + channel] = (unsigned char)val;
            pixelIdx++;
        }
    }
    if (pixelIdx < pixelCount) { LOGE("premature end of PPM data"); return IMAGE_ERROR_FILE_READ_FAILED; }
    return IMAGE_ERROR_OK;
}

static ImageError ReadBinaryPixels(FILE* fp, unsigned char* image, size_t byteCount) {
    size_t n = fread(image, 1, byteCount, fp);
    if (n != byteCount) { LOGE("binary read incomplete"); return IMAGE_ERROR_FILE_READ_FAILED; }
    return IMAGE_ERROR_OK;
}

// Unpack a P4 (binary PBM) bitmap into one byte per pixel.
// Netpbm packs each row MSB-first, (width+7)/8 bytes per row; bit 1 = black.
// Output convention matches the P1/P2 ASCII path and PpmWrite's P1 writer:
// nonzero byte = black (255), zero byte = white (0).
static void UnpackPbmBits(const unsigned char* packed, unsigned char* dst,
                          int width, int height) {
    int stride = (width + 7) / 8;
    for (int y = 0; y < height; ++y) {
        const unsigned char* srcRow = packed + static_cast<size_t>(y) * stride;
        unsigned char* dstRow = dst + static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x) {
            int bit = (srcRow[x >> 3] >> (7 - (x & 7))) & 1;
            dstRow[x] = bit ? 255 : 0;
        }
    }
}

int PpmRead(const char* filename, Image::ImageBuffer& out, int& type)
{
    out.Reset();
    FILE* fp = fopen(filename, "rb");
    if (!fp) { LOGE("cannot open PPM: %s", filename); return IMAGE_ERROR_FILE_OPEN_FAILED; }

    std::string magic = ReadPpmToken(fp);
    std::string wStr = ReadPpmToken(fp);
    std::string hStr = ReadPpmToken(fp);
    // P1/P4 (PBM) have no maxval token — pixel data starts right after the
    // height.  ReadPpmToken already consumes the single whitespace following
    // each token, so reading a maxval here would swallow data bytes.
    bool hasMaxVal = (magic == "P2" || magic == "P3" || magic == "P5" || magic == "P6");
    std::string mvStr = hasMaxVal ? ReadPpmToken(fp) : std::string();

    if (magic.empty() || wStr.empty() || hStr.empty()) { fclose(fp); return IMAGE_ERROR_FILE_READ_FAILED; }

    int w = 0, h = 0, maxVal = 255;
    if (!ParseIntToken(wStr, w) || !ParseIntToken(hStr, h) || w <= 0 || h <= 0)
    {
        fclose(fp); return IMAGE_ERROR_INVALID_SIZE;
    }
    if (!mvStr.empty() && (!ParseIntToken(mvStr, maxVal) || maxVal <= 0))
    {
        fclose(fp); return IMAGE_ERROR_INVALID_FORMAT;
    }

    int width = w, height = h, channels = 0;
    // 64-bit guards: crafted headers may declare dimensions up to INT32_MAX;
    // compute all byte counts in int64 and reject overflows before malloc.
    const int64_t pixelCount = static_cast<int64_t>(w) * static_cast<int64_t>(h);
    int bytesPerPixel = 1;
    bool isAscii = false;
    bool isPackedBits = false;   // P4: bitmap rows, (w+7)/8 bytes per row

    if (magic == "P1") { type = PPMType_FMT_P1; channels = 1; bytesPerPixel = 1; isAscii = true; }
    else if (magic == "P2") { type = PPMType_FMT_P2; channels = 1; bytesPerPixel = 1; isAscii = true; }
    else if (magic == "P3") { type = PPMType_FMT_P3; channels = 3; bytesPerPixel = 3; isAscii = true; }
    else if (magic == "P4") { type = PPMType_FMT_P4; channels = 1; bytesPerPixel = 1; isAscii = false; isPackedBits = true; }
    else if (magic == "P5") { type = PPMType_FMT_P5; channels = 1; bytesPerPixel = 1; isAscii = false; }
    else if (magic == "P6") { type = PPMType_FMT_P6; channels = 3; bytesPerPixel = 3; isAscii = false; }
    else { LOGE("unknown PPM magic: %s", magic.c_str()); fclose(fp); return IMAGE_ERROR_FORMAT_UNKNOWN; }

    // Pixel buffer: one byte per sample (P4 is unpacked to 0/255 bytes).
    const int64_t allocBytes = pixelCount * bytesPerPixel;
    // P4 files store packed rows: (w+7)/8 bytes per row.
    const int64_t fileBytes = isPackedBits
        ? static_cast<int64_t>((w + 7) / 8) * h
        : allocBytes;
    if (pixelCount <= 0 || allocBytes > static_cast<int64_t>(INT32_MAX))
    {
        fclose(fp); return IMAGE_ERROR_INVALID_SIZE;
    }

    Image::ImageBuffer buf = Image::ImageBuffer::Alloc(width, height, channels);
    if (!buf.Valid() || buf.size < static_cast<size_t>(allocBytes))
    {
        fclose(fp);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }
    unsigned char* image = buf.data;

    ImageError err;
    if (isPackedBits)
    {
        std::vector<unsigned char> packed(static_cast<size_t>(fileBytes));
        err = ReadBinaryPixels(fp, packed.data(), static_cast<size_t>(fileBytes));
        if (err == IMAGE_ERROR_OK)
            UnpackPbmBits(packed.data(), image, w, h);
    }
    else if (isAscii)
        err = ReadAsciiPixels(fp, image, static_cast<int>(pixelCount), bytesPerPixel, maxVal);
    else {
        err = ReadBinaryPixels(fp, image, static_cast<size_t>(allocBytes));
    }

    fclose(fp);

    if (err != IMAGE_ERROR_OK)
        return err;

    out = std::move(buf);
    return IMAGE_ERROR_OK;
}

// Convert one source pixel to an 8-bit gray value.  channels 1/2 are treated
// as (gray[, alpha]); 3/4 as RGB(A) with Rec.601 luma weights.
static unsigned char PnmGrayFromPixel(const unsigned char* p, int channels) {
    if (channels <= 2) return p[0];
    return static_cast<unsigned char>((77u * p[0] + 150u * p[1] + 29u * p[2]) >> 8);
}

// Expand one source pixel to RGB.  channels 1/2 replicate gray; alpha is dropped.
static void PnmRgbFromPixel(const unsigned char* p, int channels, unsigned char rgb[3]) {
    if (channels <= 2) {
        rgb[0] = rgb[1] = rgb[2] = p[0];
    } else {
        rgb[0] = p[0]; rgb[1] = p[1]; rgb[2] = p[2];
    }
}

int PpmWrite(const char* filename, int width, int height,
             int channels, int type, unsigned char* image)
{
    if (!image) return IMAGE_ERROR_NULL_POINTER;
    if (channels < 1 || channels > 4) return IMAGE_ERROR_INVALID_FORMAT;
    FILE* fp = fopen(filename, "wb");
    if (!fp) { LOGE("cannot create PPM: %s", filename); return IMAGE_ERROR_FILE_OPEN_FAILED; }

    // 64-bit guard: reject crafted sizes before any loop/fwrite.
    // 4 = max bytes per sample across PPM types (P3/P6 use 3, P4/P5 use 1).
    if (width <= 0 || height <= 0 ||
        static_cast<int64_t>(width) * height > (static_cast<int64_t>(INT32_MAX) / 4))
    {
        fclose(fp); return IMAGE_ERROR_INVALID_SIZE;
    }
    int pixelCount = width * height;
    const unsigned char* src = image;
    switch (type) {
    case PPMType_FMT_P1: // ASCII PBM
        fprintf(fp, "P1\n%d %d\n", width, height);
        for (int i = 0; i < pixelCount; i++) {
            const unsigned char* p = src + static_cast<size_t>(i) * channels;
            int black = (channels <= 2) ? (p[0] != 0)
                                        : (PnmGrayFromPixel(p, channels) < 128);
            fprintf(fp, "%d%s", black ? 1 : 0, ((i + 1) % width == 0) ? "\n" : " ");
        }
        break;
    case PPMType_FMT_P2: // ASCII PGM
        fprintf(fp, "P2\n%d %d\n255\n", width, height);
        for (int i = 0; i < pixelCount; i++) {
            const unsigned char* p = src + static_cast<size_t>(i) * channels;
            fprintf(fp, "%d%s", PnmGrayFromPixel(p, channels),
                    ((i + 1) % width == 0) ? "\n" : " ");
        }
        break;
    case PPMType_FMT_P3: // ASCII PPM
        fprintf(fp, "P3\n%d %d\n255\n", width, height);
        for (int i = 0; i < pixelCount; i++) {
            unsigned char rgb[3];
            PnmRgbFromPixel(src + static_cast<size_t>(i) * channels, channels, rgb);
            fprintf(fp, "%d %d %d%s", rgb[0], rgb[1], rgb[2],
                    ((i + 1) % width == 0) ? "\n" : " ");
        }
        break;
    case PPMType_FMT_P4: {
        // Netpbm packs each row MSB-first, (width+7)/8 bytes per row;
        // bit 1 = black.  Matches UnpackPbmBits on the read side.
        fprintf(fp, "P4\n%d %d\n", width, height);
        int stride = (width + 7) / 8;
        std::vector<unsigned char> row(static_cast<size_t>(stride));
        for (int y = 0; y < height; ++y) {
            std::fill(row.begin(), row.end(), 0);
            const unsigned char* srcRow = src + static_cast<size_t>(y) * width * channels;
            for (int x = 0; x < width; ++x) {
                const unsigned char* p = srcRow + static_cast<size_t>(x) * channels;
                int black = (channels <= 2) ? (p[0] != 0)
                                            : (PnmGrayFromPixel(p, channels) < 128);
                if (black)
                    row[x >> 3] |= static_cast<unsigned char>(0x80 >> (x & 7));
            }
            fwrite(row.data(), 1, static_cast<size_t>(stride), fp);
        }
        break;
    }
    case PPMType_FMT_P5: {
        fprintf(fp, "P5\n%d %d\n255\n", width, height);
        if (channels == 1) {
            fwrite(src, 1, static_cast<size_t>(pixelCount), fp);
        } else {
            std::vector<unsigned char> line(static_cast<size_t>(width));
            for (int y = 0; y < height; ++y) {
                const unsigned char* srcRow = src + static_cast<size_t>(y) * width * channels;
                for (int x = 0; x < width; ++x)
                    line[x] = PnmGrayFromPixel(srcRow + static_cast<size_t>(x) * channels, channels);
                fwrite(line.data(), 1, line.size(), fp);
            }
        }
        break;
    }
    case PPMType_FMT_P6: {
        fprintf(fp, "P6\n%d %d\n255\n", width, height);
        if (channels == 3) {
            fwrite(src, 1, static_cast<size_t>(pixelCount) * 3, fp);
        } else {
            std::vector<unsigned char> line(static_cast<size_t>(width) * 3);
            unsigned char rgb[3];
            for (int y = 0; y < height; ++y) {
                const unsigned char* srcRow = src + static_cast<size_t>(y) * width * channels;
                for (int x = 0; x < width; ++x) {
                    PnmRgbFromPixel(srcRow + static_cast<size_t>(x) * channels, channels, rgb);
                    line[x * 3 + 0] = rgb[0];
                    line[x * 3 + 1] = rgb[1];
                    line[x * 3 + 2] = rgb[2];
                }
                fwrite(line.data(), 1, line.size(), fp);
            }
        }
        break;
    }
    default: fclose(fp); return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    fclose(fp);
    return IMAGE_ERROR_OK;
}
