#ifndef GLFORMATTRANS_H
#define GLFORMATTRANS_H

#ifdef __cplusplus
extern "C" {
#endif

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

#ifdef __cplusplus
}
#endif

#endif // GLFORMATTRANS_H
