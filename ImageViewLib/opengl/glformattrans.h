#ifndef GLFORMATTRANS_H
#define GLFORMATTRANS_H

namespace ImageGL
{

/**
 * @brief Last GPU format conversion error.
 */
const char* GlFormatLastError(void);

/**
 * @brief Convert raw pixels in any supported ImgFormat to RGBA8 on the GPU.
 *
 * The implementation acquires the headless OpenGL context when necessary and
 * restores the previous context on return. @p format uses the numeric values
 * from Format::ImgFormat (imageformat.h).
 *
 * @param src     Raw source pixels.
 * @param format  Source pixel format.
 * @param width   Image width in pixels.
 * @param height  Image height in pixels.
 * @param dst     Output buffer (width * height * 4 bytes).
 * @return 0 on success, -1 on failure.
 */
int GlFormatConvert(const unsigned char* src, int format,
                    int width, int height, unsigned char* dst);

/**
 * @brief Convert raw pixels in any supported ImgFormat to RGB24 on the GPU.
 *
 * Shares the conversion shaders with GlFormatConvert(), but renders into an
 * RGB8 render target and reads back GL_RGB, so @p dst receives exactly
 * width * height * 3 bytes with tightly packed rows (GL_PACK_ALIGNMENT 1).
 * Any alpha channel in the source or shader output is discarded; for formats
 * without a meaningful alpha the RGB result is identical to GlFormatConvert().
 *
 * @param src     Raw source pixels.
 * @param format  Source pixel format (numeric Format::ImgFormat value).
 * @param width   Image width in pixels.
 * @param height  Image height in pixels.
 * @param dst     Output buffer (width * height * 3 bytes).
 * @return 0 on success, -1 on failure.
 */
int GlFormatConvertToRgb24(const unsigned char* src, int format,
                           int width, int height, unsigned char* dst);

} // namespace ImageGL

#endif // GLFORMATTRANS_H
