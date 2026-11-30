#ifndef __IMAGE_HEIF_H__
#define __IMAGE_HEIF_H__

#include <vector>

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
 * @brief Probe the luma bit depth of a HEIF/AVIF file without decoding pixels.
 * @return 8/10/12/... bit depth, or 0 when unavailable.
 */
int HeifProbeBitDepth(const char* filename);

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

// ============================================================================
// 10/12-bit HEIF/AVIF I/O (library-level API; independent of the 8-bit
// ImageBuffer pipeline). Samples are interleaved, tightly packed uint16_t in
// little-endian byte order, right-aligned to bitsPerChannel
// (e.g. 0..1023 for 10-bit).
// ============================================================================

/**
 * @brief Decoded high-bit-depth image plus its color description.
 */
struct HeifImage16
{
    int width = 0;
    int height = 0;
    int channels = 0;              // 3 (RGB) or 4 (RGBA)
    int bitsPerChannel = 0;        // actual decoded range (typically 10 or 12)
    int transferCode = 0;          // nclx transfer_characteristics
    int colorPrimaries = 0;        // nclx color_primaries
    int matrixCoefficients = 0;    // nclx matrix_coefficients
    bool fullRange = false;
    bool bt2020Primaries = false;
    float sourcePeakNits = 0.0f;   // from MaxCLL or ST 2086 mastering peak
    unsigned maxContentLightLevel = 0;
    unsigned maxPicAverageLightLevel = 0;
    double maxDisplayMasteringLuminance = 0.0;
    double minDisplayMasteringLuminance = 0.0;
    std::vector<uint16_t> samples; // interleaved, tight, width*height*channels
};

/**
 * @brief Read a HEIF/AVIF file preserving its bit depth and color metadata.
 *
 * Decodes the primary image to 16-bit samples without tone mapping or
 * down-conversion, so 10/12-bit sources keep their precision. `preferredChannels`
 * selects 3 (RGB) or 4 (RGBA); any other value is treated as 4.
 *
 * @param filename          Path to the HEIF/AVIF file.
 * @param out               [out] Samples and color metadata.
 * @param preferredChannels 3 or 4 (default 4).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int HeifRead16(const char* filename, HeifImage16& out,
               int preferredChannels = 4);

/**
 * @brief Options for writing high-bit-depth AVIF.
 *
 * Pass nullptr for SDR BT.709 10-bit defaults. struct_size must be 0 or
 * sizeof(HeifWrite16Options).
 */
typedef struct HeifWrite16Options
{
    int struct_size;
    int quality;              // 0..100 (default 90)
    int speed;                // 0..9 (default 6)
    int threads;              // >=0 (default 0 = encoder default)
    int full_chroma;          // 1 = 4:4:4, 0 = 4:2:0 (needs even dimensions)
    int bit_depth;            // 10 or 12
    int channels;             // 3 or 4
    int transfer;             // nclx transfer_characteristics (default BT.709)
    int color_primaries;      // nclx color_primaries (default BT.709)
    int matrix_coefficients;  // nclx matrix_coefficients (default BT.709)
    int full_range;           // default 1
    float peak_nits;          // HDR only; 0 = derive from samples
    float min_nits;           // HDR only (default 0.005)
} HeifWrite16Options;

/**
 * @brief Whether high-bit-depth AVIF writing is available (AV1 encoder).
 */
bool HeifWrite16Supported(void);

/**
 * @brief Last high-bit-depth writer error for the calling thread.
 */
const char* HeifWrite16LastError(void);

/**
 * @brief Write high-bit-depth AVIF (10/12-bit, RGB or RGBA).
 *
 * Only `.avif` (AV1) output is supported here; the bundled libheif has no
 * HEVC encoder. Samples must follow the same contract as HeifImage16::samples.
 * HDR (PQ/HLG) transfers derive MaxCLL/MaxFALL and the ST 2086 mastering
 * volume from peak_nits/min_nits.
 *
 * @param filename  Output path; must end in .avif.
 * @param width     Image width in pixels.
 * @param height    Image height in pixels.
 * @param samples   Interleaved uint16 samples.
 * @param options   Optional writer options; null uses SDR BT.709 defaults.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int HeifWrite16(const char* filename, int width, int height,
                const uint16_t* samples, const HeifWrite16Options* options);

#endif
