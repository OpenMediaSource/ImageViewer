#ifndef WATERMARK_TEXT_H
#define WATERMARK_TEXT_H

#include <string>
#include <vector>

namespace ImageGL
{

struct WatermarkTextBitmap
{
    int width = 0;
    int height = 0;
    std::vector<unsigned char> rgba;
};

// Rasterizes a single line of printable ASCII into an RGBA8 bitmap. RGB is
// white and alpha holds the glyph coverage. Lowercase characters are rendered
// in uppercase; unsupported printable characters use '?'.
bool BuildWatermarkTextBitmap(const std::string& text, int fontPixelHeight,
                              WatermarkTextBitmap& out, std::string& error);

} // namespace ImageGL

#endif // WATERMARK_TEXT_H
