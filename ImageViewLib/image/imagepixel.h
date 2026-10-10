#ifndef IMAGE_PIXEL_H
#define IMAGE_PIXEL_H
#include <string>
#include <vector>
#include "imageformat.h"

// ============================================================================
// Per-pixel read/write helpers for all supported image formats.
//
// These functions abstract away the layout differences between packed RGB,
// YUV planar, Bayer RAW, etc., so callers can get/set a single pixel value
// without knowing the underlying byte layout.
// ============================================================================

namespace Pixel
{
    using namespace std;

    /** @brief Descriptor associating a format enum with a human-readable name. */
    struct ImageDesc {
        char name[256];
        int format;
        float bytesPerPix;
    };

    /** @brief 4-channel pixel value (e.g. RGBA, BGRA, etc.). */
    struct PixValue {
        unsigned char x;
        unsigned char y;
        unsigned char z;
        unsigned char a;
    };

    /** @brief Pixel position (x = column, y = row). */
    struct PixPos {
        unsigned int x;
        unsigned int y;
    };

    /**
     * @brief Read a single pixel value from an image buffer.
     * @param src     Raw pixel buffer (format-dependent layout).
     * @param width   Image width in pixels.
     * @param height  Image height in pixels.
     * @param value [out] Pixel value at the requested position.
     * @param pos   Position (column x, row y) to read from.
     * @param format  ImgFormat of the source buffer.
     * @return 0 on success, non-zero on failure.
     */
    int GetPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height,
                            PixValue& value, PixPos& pos, int format);

    /**
     * @brief Write a single pixel value into an image buffer.
     * @param src     Raw pixel buffer (format-dependent layout, modified in-place).
     * @param width   Image width in pixels.
     * @param height  Image height in pixels.
     * @param value Pixel value to write.
     * @param pos   Position (column x, row y) to write to.
     * @param format  ImgFormat of the buffer.
     * @return 0 on success, non-zero on failure.
     */
    int SetPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height,
                            PixValue& value, PixPos& pos, int format);
}
#endif
