#ifndef IMAGE_FORMAT_TRANS_H
#define IMAGE_FORMAT_TRANS_H

// ============================================================================
// Cross-format pixel conversion: RGB <-> YUV <-> Bayer RAW.
//
// Provides conversion functions between all major format families.
// Each direction pair (A->B) may have an optional algorithm selector:
//   SetAToBAlgorithm(int algorithm)
//
// All functions operate on raw unsigned char buffers with known dimensions.
// ============================================================================

/**
 * @brief Declare an algorithm setter for a source->destination pair.
 * @code DECLARE_TRANSTR_ALGORITHM_CALL(RGB, YUV) @endcode
 * expands to:  int SetRGBToYUVAlgorithm(int algorithm);
 */
#define DECLARE_TRANSTR_ALGORITHM_CALL(a, b) \
        int Set##a##To##b##Algorithm(int algorithm);

/** @brief Transfer algorithm selector (primarily for RAW->RGB demosaicing). */
enum TransferAlgorithm{
    TRANSFER_ALGORITHM_DEFAULT = 0,          ///< Default (implementation-defined)
    TRANSFER_ALGORITHM_RAW2RGB_BILINEAR,    ///< Bilinear interpolation
    TRANSFER_ALGORITHM_RAW2RGB_NEAREST,      ///< Nearest-neighbor
    TRANSFER_ALGORITHM_RAW2RGB_HQLINEAR,    ///< High-quality linear
    TRANSFER_ALGORITHM_RAW2RGB_EDGE_SENSE,   ///< Edge-aware demosaicing
    TRANSFER_ALGORITHM_MAX
};

// ====================================================================
// RGB -> other formats
// ====================================================================

DECLARE_TRANSTR_ALGORITHM_CALL(RGB, YUV)

/**
 * @brief Convert RGB to YUV.
 * @param rgb         Source RGB buffer.
 * @param rgb_format  Source ImgFormat (e.g. IMAGE_FORMAT_RGB24).
 * @param yuv         Destination YUV buffer (pre-allocated).
 * @param yuv_format  Target ImgFormat (e.g. IMAGE_FORMAT_NV12).
 * @param width       Image width in pixels.
 * @param height      Image height in pixels.
 * @return 0 on success, non-zero on failure.
 */
int RGBToYUV(unsigned char* rgb, int rgb_format, unsigned char* yuv,
               int yuv_format, unsigned int width, unsigned int height);

DECLARE_TRANSTR_ALGORITHM_CALL(RGB, RGB)

/**
 * @brief Convert between RGB formats (e.g. RGB24 -> RGBA, BGR -> RGB).
 * @param src        Source buffer.
 * @param rgb_format Source ImgFormat.
 * @param dst        Destination buffer (pre-allocated).
 * @param dst_format Target ImgFormat.
 * @param width      Image width.
 * @param height     Image height.
 * @return 0 on success, non-zero on failure.
 */
int RGBToRGB(unsigned char* src, int rgb_format, unsigned char* dst,
               int dst_format, unsigned int width, unsigned int height);

DECLARE_TRANSTR_ALGORITHM_CALL(RGB, RAW)

/**
 * @brief Convert RGB to Bayer RAW (mosaicked) format.
 * @param src        Source RGB buffer.
 * @param src_format Source ImgFormat.
 * @param dst        Destination RAW buffer (pre-allocated).
 * @param dst_format Target RAW ImgFormat (e.g. IMAGE_FORMAT_BAYER8_RGGB).
 * @param width      Image width.
 * @param height     Image height.
 * @return 0 on success, non-zero on failure.
 */
int RGBToRaw(unsigned char* src, int src_format, unsigned char* dst,
               int dst_format, unsigned int width, unsigned int height);

// ====================================================================
// YUV -> other formats
// ====================================================================

/**
 * @brief Convert YUV to RGB.
 * @param yuv         Source YUV buffer.
 * @param yuv_format  Source ImgFormat.
 * @param rgb         Destination RGB buffer (pre-allocated).
 * @param rgb_format  Target ImgFormat.
 * @return 0 on success, non-zero on failure.
 */
int YUVToRGB(unsigned char* yuv, int yuv_format, unsigned char* rgb,
               int rgb_format, unsigned int width, unsigned int height);

/**
 * @brief Convert between YUV formats (e.g. NV12 -> I420).
 * @return 0 on success, non-zero on failure.
 */
int YUVToYUV(unsigned char* src, int src_format, unsigned char* dst,
               int dst_format, unsigned int width, unsigned int height);

// ====================================================================
// RAW -> other formats
// ====================================================================

DECLARE_TRANSTR_ALGORITHM_CALL(RAW, RGB)

/**
 * @brief Demosaic Bayer RAW to RGB.
 * @param src        Source RAW buffer.
 * @param src_format Source RAW ImgFormat (e.g. IMAGE_FORMAT_BAYER8_RGGB).
 * @param dst        Destination RGB buffer (pre-allocated).
 * @param dst_format Target RGB ImgFormat.
 * @return 0 on success, non-zero on failure.
 */
int RawToRGB(unsigned char* src, int src_format, unsigned char* dst,
               int dst_format, unsigned int width, unsigned int height);

DECLARE_TRANSTR_ALGORITHM_CALL(RAW, RAW)

/**
 * @brief Convert between RAW formats (re-mosaic / reorder Bayer pattern).
 * @return 0 on success, non-zero on failure.
 */
int RawToRaw(unsigned char* src, int src_format, unsigned char* dst,
               int dst_format, unsigned int width, unsigned int height);

#endif
