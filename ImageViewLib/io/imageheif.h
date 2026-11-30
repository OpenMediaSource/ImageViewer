#ifndef __IMAGE_HEIF_H__
#define __IMAGE_HEIF_H__

#include "imagedefines.h"
#include "imagebuffer.h"
#include "imagemetadata.h"

// ============================================================================
// HEIF / AVIF image I/O 鈥?requires libheif (optional, guarded by HAS_LIBHEIF).
//
// libheif 1.15+ supports both HEIF and AVIF through a unified API.
// ============================================================================

/**
 * @brief Read a HEIF or AVIF file and decode to raw 8-bit RGBA pixel data.
 *
 * Decodes into an ImageBuffer that keeps the underlying heif_image alive,
 * so no per-frame copy is required even when libheif uses row padding.
 *
 * @param filename  Path to the HEIF/AVIF file.
 * @param out       [out] Decoded RGBA pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int HeifRead(const char* filename, Image::ImageBuffer& out);

/**
 * @brief Read EXIF metadata from a HEIF/AVIF file (no pixel decode).
 *
 * libheif exposes the EXIF item as a raw block; the 4-byte ISO BMFF offset
 * header is handled by ImageIO::ParseExifOffsetBlock().
 *
 * @param filename  Path to the HEIF/AVIF file.
 * @param out       [out] Parsed EXIF fields.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int HeifReadMetadata(const char* filename, Image::ImageMetadata& out);

/**
 * @brief Write raw 8-bit pixel data to a HEIF file.
 * @param filename  Output file path.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param channels  3 for RGB, 4 for RGBA.
 * @param image     Row-major interleaved pixel data.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int HeifWrite(const char* filename, int width, int height,
              int channels, unsigned char* image);

/**
 * @brief Options for writing a 10-bit HDR10 AVIF file.
 *
 * Pass nullptr to use the defaults, or fill every field explicitly.
 * struct_size must be 0 or sizeof(HeifHdrWriteOptions).
 *
 * Defaults: quality=90, speed=6, threads=0 (encoder default), full_chroma=1,
 * peak_nits=1000, min_nits=0.005.
 */
typedef struct HeifHdrWriteOptions
{
    int struct_size;
    int quality;
    int speed;
    int threads;
    int full_chroma;
    double peak_nits;
    double min_nits;
} HeifHdrWriteOptions;

/**
 * @brief Whether an AV1 encoder is available for HDR AVIF writing.
 */
bool HeifHdrWriteSupported(void);

/**
 * @brief Last HDR AVIF writer error for the calling thread.
 */
const char* HeifHdrLastError(void);

/**
 * @brief Write a 10-bit PQ10 HDR10 image as an AVIF file.
 *
 * The pixel buffer must contain tightly packed RGB, three uint16_t samples
 * per pixel in little-endian byte order, with values in the range 0..1023 and
 * rows stored top-down. The writer sets BT.2020/PQ full-range NCLX metadata,
 * derives MaxCLL/MaxFALL from the samples, and writes an ST 2086 mastering
 * display colour volume from the supplied peak/min luminance.
 *
 * @param filename Output file path; must end in .avif.
 * @param width    Image width in pixels.
 * @param height   Image height in pixels.
 * @param rgb10    Packed RGB10 pixel data.
 * @param options  Optional writer options; null uses the defaults.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int HeifWriteHdrAvif(const char* filename, int width, int height,
                     const unsigned char* rgb10,
                     const HeifHdrWriteOptions* options);

#endif
