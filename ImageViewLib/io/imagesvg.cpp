#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"

#include "imagesvg.h"

bool SvgRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
    if (!filename)
        return false;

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
        if (image)
            nsvgDelete(image);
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

    const int width = static_cast<int>(w64);
    const int height = static_cast<int>(h64);
    Image::ImageBuffer pixels = Image::ImageBuffer::Alloc(width, height, 4);
    if (!pixels.Valid()) {
        nsvgDeleteRasterizer(rast);
        nsvgDelete(image);
        return false;
    }

    nsvgRasterize(rast, image, 0.0f, 0.0f, 1.0f, pixels.data,
                  width, height, static_cast<int>(pixels.stride));

    nsvgDeleteRasterizer(rast);
    nsvgDelete(image);

    out = std::move(pixels);
    return true;
}
