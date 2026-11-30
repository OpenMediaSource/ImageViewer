#ifndef IMAGESTRUCT_H
#define IMAGESTRUCT_H

// ============================================================================
// Image format types and utility functions.
//
// Defines the canonical ImgFormat enum covering normal image formats (PNG,
// JPEG, BMP, GIF, PPM, TIFF), YUV sub-sampled formats (NV12, I420, YUY2,
// P010), RGB/BGR packed formats, grayscale, and Bayer RAW formats.
//
// Utility functions provide pixel depth, stride, format classification, and
// size calculation for each format.
// ============================================================================

namespace Format
{
    // -----------------------------------------------------------------------
    // Image format enumeration — single source of truth for all supported
    // pixel layouts used by the library.
    // -----------------------------------------------------------------------
    typedef enum {
        IMAGE_FORMAT_NONE = 0,

        // --- Normal (file) formats — decoded by ImageReader ---
        IMAGE_FORMAT_PNG,
        IMAGE_FORMAT_JPEG,
        IMAGE_FORMAT_BMP,
        IMAGE_FORMAT_GIF,
        IMAGE_FORMAT_PPM,
        IMAGE_FORMAT_PGM,
        IMAGE_FORMAT_PBM,
        IMAGE_FORMAT_XBM,
        IMAGE_FORMAT_XPM,
        IMAGE_FORMAT_TIFF,
        IMAGE_FORMAT_WEBP,
        IMAGE_FORMAT_HEIF,
        IMAGE_FORMAT_AVIF,
        IMAGE_FORMAT_RAW,
        IMAGE_FORMAT_QOI,
        IMAGE_FORMAT_ICO,
        IMAGE_FORMAT_ICNS,
        IMAGE_FORMAT_DDS,
        IMAGE_FORMAT_KTX,
        IMAGE_FORMAT_HDR,
        IMAGE_FORMAT_SVG,
        IMAGE_FORMAT_TGA,
        IMAGE_FORMAT_PSD,
        // High-bit-depth file variants. They share the HEIF/AVIF extensions but
        // carry an explicit 10/12-bit depth so the rest of the format system
        // (capability list, dropdowns, dispatch) can distinguish them.
        IMAGE_FORMAT_HEIF_10,
        IMAGE_FORMAT_HEIF_12,
        IMAGE_FORMAT_AVIF_10,
        IMAGE_FORMAT_AVIF_12,
        IMAGE_FORMAT_NORMAL_MAX,
        // YUV444 series
        IMAGE_FORMAT_YUV,
        IMAGE_FORMAT_AYUV,
        IMAGE_FORMAT_444P,
        IMAGE_FORMAT_YV24,
        IMAGE_FORMAT_YV32,
        IMAGE_FORMAT_Y410,
        IMAGE_FORMAT_Y416,
        // YUV422 series
        IMAGE_FORMAT_YUY2,
        IMAGE_FORMAT_VYUY,
        IMAGE_FORMAT_YVYU,
        IMAGE_FORMAT_P208,
        IMAGE_FORMAT_422H,
        IMAGE_FORMAT_Y210,
        IMAGE_FORMAT_Y216,
        IMAGE_FORMAT_YV16,
        IMAGE_FORMAT_NV16,
        IMAGE_FORMAT_NV61,
        IMAGE_FORMAT_P010,
        IMAGE_FORMAT_P016,
        // YUV420 series
        IMAGE_FORMAT_NV12,
        IMAGE_FORMAT_NV21,
        IMAGE_FORMAT_YV12,
        IMAGE_FORMAT_I420,
        IMAGE_FORMAT_I010,
        // YUV440 series
        IMAGE_FORMAT_422V,
        // YUV411 series
        IMAGE_FORMAT_NV11,
        IMAGE_FORMAT_411P,
        IMAGE_FORMAT_411R,
        // NV12 Tiled variants (Morton-swizzled, block-interleaved NV12 for
        // HW encoder outputs). Each macroblock of size W x H stores W*H Y
        // bytes followed by (W/2)*(H/2) interleaved UV pairs. Inside a
        // block, Y and UV are swizzled independently with 2D Morton order,
        // and blocks themselves are laid out with the same Morton order on
        // a pow2-extended grid: allocX=2^ceil(log2(ceil(w/W))), allocY
        // likewise, so buffer size = allocX*allocY*W*H*3/2 and out-of-grid
        // slots are padding. Non-padded variants require width/height
        // divisible by W/H.
        IMAGE_FORMAT_NV12_TILED4x2,
        IMAGE_FORMAT_NV12_TILED8x4,
        IMAGE_FORMAT_NV12_TILED16x8,
        IMAGE_FORMAT_NV12_TILED32x16,
        IMAGE_FORMAT_NV12_TILED64x32,
        IMAGE_FORMAT_NV12_TILED128x64,
        // Square padded variants (N x N blocks). Same Morton-swizzled layout
        // as the series above, but width/height are NOT required to be
        // divisible by N: partial edge blocks and pow2-grid holes are padding.
        IMAGE_FORMAT_NV12_TILED2x2,
        IMAGE_FORMAT_NV12_TILED4x4,
        IMAGE_FORMAT_NV12_TILED8x8,
        IMAGE_FORMAT_NV12_TILED16x16,
        IMAGE_FORMAT_NV12_TILED32x32,
        IMAGE_FORMAT_NV12_TILED64x64,
        IMAGE_FORMAT_NV12_TILED128x128,
        IMAGE_FORMAT_YUV_MAX,
        // RGB series
        IMAGE_FORMAT_RGB24,
        IMAGE_FORMAT_BGR24,
        IMAGE_FORMAT_RGBA,
        IMAGE_FORMAT_BGRA,
        IMAGE_FORMAT_ARGB,
        IMAGE_FORMAT_ABGR,
        IMAGE_FORMAT_RGBX,
        IMAGE_FORMAT_BGRX,
        IMAGE_FORMAT_XRGB,
        IMAGE_FORMAT_XBGR,
        IMAGE_FORMAT_RGBP,
        IMAGE_FORMAT_BGRP,
        IMAGE_FORMAT_BGR565,
        IMAGE_FORMAT_RGB565,
        IMAGE_FORMAT_ARGB64,
        IMAGE_FORMAT_ABGR64,
        IMAGE_FORMAT_AR30,
        IMAGE_FORMAT_AB30,
        IMAGE_FORMAT_ARGB4,//A4R4G4B4
        IMAGE_FORMAT_XRGB4,//A4R4G4B4
        IMAGE_FORMAT_A1RGB5,//A1R5G5B5
        IMAGE_FORMAT_X1RGB5,//X1R5G5B5
        IMAGE_FORMAT_RGB_MAX,
        //gray series
        IMAGE_FORMAT_Y16,
        IMAGE_FORMAT_Y8,
        IMAGE_FORMAT_Y800,
        IMAGE_FORMAT_GRAY_MAX,
        //BAYER series
        IMAGE_FORMAT_BAYER8_RGGB,
        IMAGE_FORMAT_BAYER8_GRBG,
        IMAGE_FORMAT_BAYER8_BGGR,
        IMAGE_FORMAT_BAYER8_GBRG,
        IMAGE_FORMAT_BAYER10_RGGB,
        IMAGE_FORMAT_BAYER10_GRBG,
        IMAGE_FORMAT_BAYER10_BGGR,
        IMAGE_FORMAT_BAYER10_GBRG,
        IMAGE_FORMAT_BAYER12_RGGB,
        IMAGE_FORMAT_BAYER12_GRBG,
        IMAGE_FORMAT_BAYER12_BGGR,
        IMAGE_FORMAT_BAYER12_GBRG,
        IMAGE_FORMAT_BAYER16_RGGB,
        IMAGE_FORMAT_BAYER16_GRBG,
        IMAGE_FORMAT_BAYER16_BGGR,
        IMAGE_FORMAT_BAYER16_GBRG,
        IMAGE_FORMAT_BAYER_MAX,
        //other series
        IMAGE_FORMAT_AI44,
        IMAGE_FORMAT_MAX
    }ImgFormat;

    /**
     * @brief Compute the size in bytes of a raw image buffer.
     * @param width   Image width in pixels.
     * @param height  Image height in pixels.
     * @param format  One of ImgFormat enum values.
     * @return Size in bytes, or 0 if format is unrecognized.
     */
    unsigned int CalculateImageSize(unsigned int width, unsigned int height, int format);

    /**
     * @brief Return the number of bits per pixel for a given format.
     * @param format  ImgFormat value.
     * @return Bits per pixel (e.g. 24 for RGB24, 12 for NV12).
     */
    unsigned int GetImageBitsPerPix(int format);

    /**
     * @brief Return the effective bit depth per component.
     * @param format  ImgFormat value.
     * @return Bit depth (e.g. 8, 10, 12, 16).
     */
    unsigned int GetImageDepth(int format);

    /**
     * @brief Compute the row stride (bytes per row) for a given format.
     * @param format      ImgFormat value.
     * @param width       Image width in pixels.
     * @param alignment   Byte alignment (e.g. 1, 4, 16).
     * @return Stride in bytes.
     */
    unsigned int GetImageStride(int format, int width, int alignment);

    /**
     * @brief Map a human-readable format string to an ImgFormat enum value.
     * @param value  String like "png", "nv12", "rgb24", etc.
     * @return Corresponding ImgFormat, or IMAGE_FORMAT_NONE if unknown.
     */
    int MapStringToFormat(std::string value);

    /**
     * @brief Convert an ImgFormat enum value to a human-readable string.
     * @param value  ImgFormat value.
     * @return Short name (e.g. "png", "nv12").
     */
    std::string MapFormatToString(int value);

    /** @return true if the format is a normal file-backed image (PNG, JPEG, etc.). */
    bool IsNormalFormat(int format);
    /** @return true for the explicit 10/12-bit HEIF/AVIF variants. */
    bool IsHighBitDepthFormat(int format);
    /** @return 10/12 for high-bit-depth variants, 0 otherwise. */
    int GetHighBitDepth(int format);
    /** @return the base HEIF/AVIF format for a high-bit-depth variant, else format. */
    int GetBaseFormat(int format);
    /** @return true if the format is an RGB-family packed/pixel format. */
    bool IsRGBFormat(int format);
    /** @return true if the format is a YUV sub-sampled format. */
    bool IsYUVFormat(int format);
    // Returns true and the block width/height (w x h) for NV12 Tiled variants;
    // returns false if the format is not a tiled NV12.
    bool GetTiledBlockSize(int format, int& w, int& h);
    bool IsTiledFormat(int format);
    // Returns true for the square-tile padded variants (NV12_TILED2x2 ...
    // NV12_TILED128x128) which allow width/height not divisible by N.
    bool IsTiledPaddedFormat(int format);
    // Rounds v up to the nearest power of two; v==0 returns 0.
    unsigned int NextPow2(unsigned int v);
    // Encodes (x,y) into a generalized 2D Morton index for a grid with
    // xBits x-coordinate bits and yBits y-coordinate bits: address bit 2k
    // carries x bit k, address bit 2k+1 carries y bit k. For square pow2
    // grids (xBits==yBits) this is standard Morton order.
    unsigned int MortonEncode2D(unsigned int x, unsigned int y, int xBits, int yBits);
    /** @return true if the format is a grayscale format. */
    bool IsGRAYFormat(int format);
    /** @return true if the format is a Bayer RAW format. */
    bool IsRAWFormat(int format);

    // -----------------------------------------------------------------------
    // Read/write capability flags. Raw pixel formats (YUV/RGB/GRAY/BAYER)
    // are always both; file formats depend on the available codecs and are
    // accurate at build time (optional libwebp/libheif/LibRaw included).
    // -----------------------------------------------------------------------
    enum FormatCapability {
        FORMAT_CAP_NONE  = 0,
        FORMAT_CAP_READ  = 1 << 0,
        FORMAT_CAP_WRITE = 1 << 1
    };

    /**
     * @brief Capability bitmask for a format (0 if the format is unknown).
     */
    unsigned int GetFormatCapability(int format);

    /** @return true if the format can be decoded. */
    bool IsFormatReadable(int format);

    /** @return true if the format can be encoded / written. */
    bool IsFormatWritable(int format);

    /**
     * @brief Query the list of decodable formats (map order preserved).
     * @return Vector of format enum values.
     */
    std::vector<int> QueryReadableFormats();

    /**
     * @brief Query the list of writable formats (map order preserved).
     * @return Vector of format enum values.
     */
    std::vector<int> QueryWritableFormats();

    /**
     * @brief Find the position of a format inside a format list.
     * @param formats  Format list (e.g. from QueryWritableFormats()).
     * @param format   Format enum value to locate.
     * @return Index in the list, or -1 if absent.
     */
    int GetFormatIndexIn(const std::vector<int>& formats, int format);

    /**
     * @brief Query the list of all supported ImgFormat values.
     * @return Vector of format enum values.
     */
    std::vector<int> QuerySupportFormats();
    /**
     * @brief Get the supported file extensions for a format.
     * @param value  ImgFormat value.
     * @return Space-separated lowercase extensions (e.g. "jpg jpeg jpe jfif").
     */
    std::vector<std::string> GetExtensionsFromFormat(int value);
    /**
     * @brief Get the array index for a given ImgFormat value.
     * @param value  ImgFormat value.
     * @return Index into the format metadata array, or -1 if not found.
     */
    int GetIndexFromFormat(int value);
}
#endif // IMAGESTRUCT_H
