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

namespace NsPixel
{
    using namespace std;

    /** @brief Descriptor associating a format enum with a human-readable name. */
    typedef struct
    {
        char name[256];
        int format;
        float bytes_per_pix;
    }ImageDesc;

    /** @brief 4-channel pixel value (e.g. RGBA, BGRA, etc.). */
    typedef struct __PixValue {
        unsigned char x;
        unsigned char y;
        unsigned char z;
        unsigned char a;
    }PixValue;

    /** @brief Pixel position (x = column, y = row). */
    typedef struct __PixPos {
        unsigned int x;
        unsigned int y;
    }PixPos;

    /**
     * @brief Read a single pixel value from an image buffer.
     * @param src     Raw pixel buffer (format-dependent layout).
     * @param width   Image width in pixels.
     * @param height  Image height in pixels.
     * @param p_value [out] Pixel value at the requested position.
     * @param p_pos   Position (column x, row y) to read from.
     * @param format  ImgFormat of the source buffer.
     * @return 0 on success, non-zero on failure.
     */
    int getPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height,
                            PixValue& p_value, PixPos& p_pos, int format);

    /**
     * @brief Write a single pixel value into an image buffer.
     * @param src     Raw pixel buffer (format-dependent layout, modified in-place).
     * @param width   Image width in pixels.
     * @param height  Image height in pixels.
     * @param p_value Pixel value to write.
     * @param p_pos   Position (column x, row y) to write to.
     * @param format  ImgFormat of the buffer.
     * @return 0 on success, non-zero on failure.
     */
    int setPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height,
                            PixValue& p_value, PixPos& p_pos, int format);
}
#endif
