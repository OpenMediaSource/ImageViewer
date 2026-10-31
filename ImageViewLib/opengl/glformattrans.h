#ifndef GLFORMATTRANS_H
#define GLFORMATTRANS_H

#include <cstddef>

namespace ImageGL
{

/**
 * @brief Last GPU format conversion error.
 */
const char* GlFormatLastError(void);

/**
 * @brief Convert raw pixels between ImgFormats on the GPU.
 *
 * The interface accepts an arbitrary source/destination format pair. The
 * current implementation supports every source format that has a conversion
 * shader (query with GlFormatConvertSupported()) and the RGBA8 / RGB24
 * destinations; any other destination format fails with a descriptive
 * GlFormatLastError() message. YUV/half-planar encoders such as NV12, P010 or
 * YUYV are not implemented yet — adding them extends the implementation only,
 * this signature stays stable.
 *
 * The implementation acquires the headless OpenGL context when necessary and
 * restores the previous context on return. @p srcFormat / @p dstFormat use the
 * numeric values from Format::ImgFormat (imageformat.h).
 *
 * @param src       Raw source pixels.
 * @param srcFormat Source pixel format.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param dst       Destination buffer, sized with GlFormatConvertOutputSize().
 * @param dstFormat Destination pixel format.
 * @return 0 on success, -1 on failure (see GlFormatLastError()).
 */
int GlFormatConvert(const unsigned char* src, int srcFormat,
                    int width, int height,
                    unsigned char* dst, int dstFormat);

/**
 * @brief Bytes required in the destination buffer for a conversion.
 *
 * RGBA8: width * height * 4. RGB24: width * height * 3 with tightly packed
 * rows (GL_PACK_ALIGNMENT 1). Unsupported destination formats return 0.
 */
size_t GlFormatConvertOutputSize(int width, int height, int dstFormat);

/**
 * @brief Whether this build can convert @p srcFormat to @p dstFormat on the GPU.
 *
 * True when the source format has a conversion shader and the destination is
 * RGBA8 or RGB24.
 */
bool GlFormatConvertSupported(int srcFormat, int dstFormat);

} // namespace ImageGL

#endif // GLFORMATTRANS_H
