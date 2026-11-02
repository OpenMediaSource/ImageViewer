#ifndef GLHDR_H
#define GLHDR_H

#include <cstddef>

namespace ImageGL
{

/**
 * @brief HDR10 (PQ10) conversion parameters.
 *
 * The structure is versioned by @ref struct_size. A caller may pass 0 for
 * struct_size when configuring, and should pass sizeof(GlHdrConfig) when
 * reading the current configuration.
 */
typedef struct GlHdrConfig
{
    int struct_size;
    int enabled;
    float sdr_white_nits;
    float diffuse_white_nits;
    float peak_nits;
    float highlight_knee;
    float highlight_gamma;
} GlHdrConfig;

/**
 * @brief Set the parameters used by GlHdrConvert().
 *
 * Invalid values leave the previous configuration unchanged.
 *
 * @return 0 on success, -1 on failure (see GlHdrLastError()).
 */
int GlHdrConfigure(const GlHdrConfig* config);

/**
 * @brief Read the current HDR conversion parameters.
 *
 * @return 0 on success, -1 on failure (see GlHdrLastError()).
 */
int GlHdrGetConfig(GlHdrConfig* out);

/**
 * @brief Restore the default HDR conversion parameters.
 */
void GlHdrResetConfig(void);

/**
 * @brief Whether this build can run the GPU HDR conversion.
 *
 * This checks for a headless OpenGL 3.3+ context and compiles the HDR
 * shader. It does not check whether an AV1 encoder is available.
 */
bool GlHdrIsAvailable(void);

/**
 * @brief Last HDR conversion error for the calling thread.
 */
const char* GlHdrLastError(void);

/**
 * @brief Bytes required for the packed RGB10 output of GlHdrConvert().
 *
 * The result is width * height * 3 * 2, or 0 for invalid dimensions.
 */
size_t GlHdrConvertOutputSize(int width, int height);

/**
 * @brief Convert an SDR image to HDR10 PQ10 on the GPU.
 *
 * The output is tightly packed RGB, three uint16_t samples per pixel in
 * little-endian byte order, with values in the range 0..1023. Rows are
 * stored top-down. RGBA and RGB24 sources are uploaded directly as sRGB;
 * other ImgFormat sources are first converted to RGBA with GlFormatConvert().
 *
 * @param src        Source pixels.
 * @param srcFormat  Source Format::ImgFormat value.
 * @param width      Image width in pixels.
 * @param height     Image height in pixels.
 * @param dst        Destination buffer, sized with GlHdrConvertOutputSize().
 * @return 0 on success, -1 on failure (see GlHdrLastError()).
 */
int GlHdrConvert(const unsigned char* src, int srcFormat,
                 int width, int height, unsigned char* dst);

} // namespace ImageGL

#endif // GLHDR_H
