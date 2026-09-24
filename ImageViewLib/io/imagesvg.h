#ifndef _IMAGE_SVG_H_
#define _IMAGE_SVG_H_
#include <stdint.h>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
#include "nanosvg.h"
#include "nanosvgrast.h"

/**
 * Read an SVG (XML vector graphics) file and rasterize it to RGBA pixels.
 *
 * Uses the bundled nanosvg parser/rasterizer (header-only, implemented in
 * imageio.cpp via NANOSVG_IMPLEMENTATION).  The image is rendered at its
 * intrinsic size (1:1 scale; CSS units are converted to px by nanosvg).
 * Output is 4-channel RGBA.
 *
 * @param filename  Input SVG file path
 * @param width     [out] Raster width in pixels
 * @param height    [out] Raster height in pixels
 * @param channels  [out] Always 4 (RGBA)
 * @param pixels    [out] Pointer to the rasterized pixel buffer.  Do NOT
 *                  free it — its lifetime is managed internally until the
 *                  next SvgRead call or process exit.
 * @return          true on success, false on error
 */
static bool SvgRead(const std::string& filename,
                    int& width,
                    int& height,
                    int& channels,
                    unsigned char*& pixels) {
    // Open file
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open())
        return false;
    std::string content((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());
    file.close();
    if (content.empty())
        return false;

    // nsvgParse modifies the buffer in place and expects a NUL terminator.
    // Units "px" at 96 dpi map CSS lengths 1:1 onto raster pixels.
    std::vector<char> buf(content.begin(), content.end());
    buf.push_back('\0');

    NSVGimage* image = nsvgParse(buf.data(), "px", 96.0f);
    if (!image || image->width <= 0.0f || image->height <= 0.0f) {
        if (image) nsvgDelete(image);
        return false;
    }

    const int64_t w64 = static_cast<int64_t>(image->width + 0.5f);
    const int64_t h64 = static_cast<int64_t>(image->height + 0.5f);
    const int64_t MAX_DIMENSION = 16384;
    if (w64 <= 0 || h64 <= 0 || w64 > MAX_DIMENSION || h64 > MAX_DIMENSION) {
        nsvgDelete(image);
        return false;
    }

    NSVGrasterizer* rast = nsvgCreateRasterizer();
    if (!rast) {
        nsvgDelete(image);
        return false;
    }

    width = static_cast<int>(w64);
    height = static_cast<int>(h64);
    channels = 4;

    int64_t allocSize64 = w64 * h64 * 4;
    // Compare as unsigned: casting SIZE_MAX (2^64-1) to int64_t yields -1
    // on 64-bit builds, which would reject every allocation (the same
    // pitfall that once broke XbmRead).
    if (allocSize64 <= 0 ||
        static_cast<uint64_t>(allocSize64) > static_cast<uint64_t>(SIZE_MAX)) {
        nsvgDeleteRasterizer(rast);
        nsvgDelete(image);
        return false;
    }

    pixels = static_cast<unsigned char*>(malloc(static_cast<size_t>(allocSize64)));
    if (!pixels) {
        nsvgDeleteRasterizer(rast);
        nsvgDelete(image);
        return false;
    }

    nsvgRasterize(rast, image, 0.0f, 0.0f, 1.0f, pixels, width, height, width * 4);

    nsvgDeleteRasterizer(rast);
    nsvgDelete(image);

    // Keep the buffer alive until the next SvgRead or process exit
    // (same convention as XbmRead/XpmRead in imagexpm.h).
    static std::shared_ptr<unsigned char> svgBuf = nullptr;
    svgBuf = std::shared_ptr<unsigned char>(pixels, free);
    return true;
}
#endif
