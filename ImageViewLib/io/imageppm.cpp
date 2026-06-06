#include <stdio.h>
#include <string>
#include <string.h>
#include <stdlib.h>
#include <memory>
#include <assert.h>
#include "log.h"
#include "imageppm.h"
#include "imagedefines.h"

// ===================================================================
// PPM format: P1/P4=PBM, P2/P5=PGM, P3/P6=PPM
// ===================================================================

// Skip a line: read until newline or EOF
static void skipLine(FILE* fp) {
    int c;
    while ((c = fgetc(fp)) != EOF && c != '\n') { }
}

// Read next non-comment token from PPM header
static std::string readPpmToken(FILE* fp) {
    std::string token;
    int c;
    while ((c = fgetc(fp)) != EOF) {
        if (c == '#') { skipLine(fp); }
        else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') { token.push_back((char)c); break; }
    }
    if (c == EOF) return token;
    while ((c = fgetc(fp)) != EOF) {
        if (c == '#') { skipLine(fp); }
        else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { break; }
        else { token.push_back((char)c); }
    }
    return token;
}

static bool parseIntToken(const std::string& token, int& value) {
    if (token.empty()) return false;
    char* end = nullptr;
    long v = strtol(token.c_str(), &end, 10);
    if (end == token.c_str() || *end != '\0') return false;
    if (v < 0 || v > INT32_MAX) return false;
    value = (int)v;
    return true;
}

static ImageError readAsciiPixels(FILE* fp, unsigned char* image,
                                   int pixelCount, int bytesPerPixel, int maxVal) {
    int c, channel = 0, pixelIdx = 0;
    std::string numStr;
    while (pixelIdx < pixelCount && (c = fgetc(fp)) != EOF) {
        if (c == '#') { skipLine(fp); continue; }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (!numStr.empty()) {
                int val;
                if (!parseIntToken(numStr, val)) { return IMAGE_ERROR_FILE_READ_FAILED; }
                if (maxVal > 0 && maxVal != 255) val = (val * 255) / maxVal;
                if (val > 255) val = 255; if (val < 0) val = 0;
                image[pixelIdx * bytesPerPixel + channel] = (unsigned char)val;
                channel++; if (channel >= bytesPerPixel) { channel = 0; pixelIdx++; }
                numStr.clear();
            }
        } else { numStr.push_back((char)c); }
    }
    if (!numStr.empty() && pixelIdx < pixelCount) {
        int val; if (parseIntToken(numStr, val)) {
            if (maxVal > 0 && maxVal != 255) val = (val * 255) / maxVal;
            if (val > 255) val = 255; if (val < 0) val = 0;
            image[pixelIdx * bytesPerPixel + channel] = (unsigned char)val;
            pixelIdx++;
        }
    }
    if (pixelIdx < pixelCount) { LOGE("premature end of PPM data"); return IMAGE_ERROR_FILE_READ_FAILED; }
    return IMAGE_ERROR_OK;
}

static ImageError readBinaryPixels(FILE* fp, unsigned char* image, int byteCount) {
    size_t n = fread(image, 1, byteCount, fp);
    if (n != (size_t)byteCount) { LOGE("binary read incomplete"); return IMAGE_ERROR_FILE_READ_FAILED; }
    return IMAGE_ERROR_OK;
}

int PpmRead(const char* filename, int& width, int& height,
    int& channels, int& type, unsigned char*& image)
{
    FILE* fp = fopen(filename, "rb");
    if (!fp) { LOGE("cannot open PPM: %s", filename); return IMAGE_ERROR_FILE_OPEN_FAILED; }

    std::string magic = readPpmToken(fp);
    std::string wStr = readPpmToken(fp);
    std::string hStr = readPpmToken(fp);
    std::string mvStr = readPpmToken(fp);

    if (magic.empty() || wStr.empty() || hStr.empty()) { fclose(fp); return IMAGE_ERROR_FILE_READ_FAILED; }

    int w = 0, h = 0, maxVal = 255;
    if (!parseIntToken(wStr, w) || !parseIntToken(hStr, h) || w <= 0 || h <= 0)
    {
        fclose(fp); return IMAGE_ERROR_INVALID_SIZE;
    }
    if (!mvStr.empty() && (!parseIntToken(mvStr, maxVal) || maxVal <= 0))
    {
        fclose(fp); return IMAGE_ERROR_INVALID_FORMAT;
    }

    width = w; height = h;
    int bytesPerPixel = 1, pixelCount = w * h, dataSize = 0;
    bool isAscii = false;
    bool localBufOwner = (image == nullptr ? true : false);

    if (magic == "P1") { type = PPMType_FMT_P1; channels = 1; bytesPerPixel = 1; isAscii = true; }
    else if (magic == "P2") { type = PPMType_FMT_P2; channels = 1; bytesPerPixel = 1; isAscii = true; }
    else if (magic == "P3") { type = PPMType_FMT_P3; channels = 3; bytesPerPixel = 3; isAscii = true; }
    else if (magic == "P4") { type = PPMType_FMT_P4; channels = 1; bytesPerPixel = 1; isAscii = false; }
    else if (magic == "P5") { type = PPMType_FMT_P5; channels = 1; bytesPerPixel = 1; isAscii = false; }
    else if (magic == "P6") { type = PPMType_FMT_P6; channels = 3; bytesPerPixel = 3; isAscii = false; }
    else { LOGE("unknown PPM magic: %s", magic.c_str()); fclose(fp); return IMAGE_ERROR_FORMAT_UNKNOWN; }

    dataSize = pixelCount * bytesPerPixel;
    if (localBufOwner)
    {
        image = (unsigned char*)malloc(dataSize);
    }
    if (!image) { fclose(fp); return IMAGE_ERROR_OUT_OF_MEMORY; }

    // Read data BEFORE transferring ownership.  If the read fails we must
    // free the buffer ourselves; leaving it in the static shared_ptr would
    // cause heap corruption on program shutdown.
    ImageError err;
    if (isAscii)
        err = readAsciiPixels(fp, image, pixelCount, bytesPerPixel, maxVal);
    else {
        fgetc(fp);  // consume single whitespace after maxval
        err = readBinaryPixels(fp, image, dataSize);
    }

    fclose(fp);

    if (err != IMAGE_ERROR_OK) {
        if (localBufOwner) { free(image); }
        image = nullptr;
        return err;
    }

    // Transfer ownership on success — the caller gets a raw pointer while
    // bufHolder guarantees lifetime until the next PpmRead or exit.
    static std::shared_ptr<unsigned char> bufHolder = nullptr;
    if (localBufOwner)
        bufHolder = std::shared_ptr<unsigned char>(image, free);
    return IMAGE_ERROR_OK;
}

int PpmWrite(const char* filename, int width, int height,
             int channels, int type, unsigned char* image)
{
    if (!image) return IMAGE_ERROR_NULL_POINTER;
    FILE* fp = fopen(filename, "wb");
    if (!fp) { LOGE("cannot create PPM: %s", filename); return IMAGE_ERROR_FILE_OPEN_FAILED; }

    int pixelCount = width * height;
    switch (type) {
    case PPMType_FMT_P1: // ASCII PBM
        fprintf(fp, "P1\n%d %d\n", width, height);
        for (int i = 0; i < pixelCount; i++)
            fprintf(fp, "%d%s", image[i] ? 1 : 0, ((i + 1) % width == 0) ? "\n" : " ");
        break;
    case PPMType_FMT_P2: // ASCII PGM
        fprintf(fp, "P2\n%d %d\n255\n", width, height);
        for (int i = 0; i < pixelCount; i++)
            fprintf(fp, "%d%s", image[i], ((i + 1) % width == 0) ? "\n" : " ");
        break;
    case PPMType_FMT_P3: // ASCII PPM
        fprintf(fp, "P3\n%d %d\n255\n", width, height);
        for (int i = 0; i < pixelCount * 3; i++)
            fprintf(fp, "%d%s", image[i], ((i + 1) % (width * 3) == 0) ? "\n" : " ");
        break;
    case PPMType_FMT_P4: fprintf(fp, "P4\n%d %d\n", width, height); fwrite(image, 1, pixelCount, fp); break;
    case PPMType_FMT_P5: fprintf(fp, "P5\n%d %d\n255\n", width, height); fwrite(image, 1, pixelCount, fp); break;
    case PPMType_FMT_P6: fprintf(fp, "P6\n%d %d\n255\n", width, height); fwrite(image, 1, pixelCount * 3, fp); break;
    default: fclose(fp); return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    fclose(fp);
    return IMAGE_ERROR_OK;
}
