#ifndef IMAGE_HDR_H
#define IMAGE_HDR_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "imagedefines.h"
#include "imagebuffer.h"

// ============================================================================
// HDR image I/O and HDR-to-SDR conversion.
//
// This module owns:
//   - Radiance (.hdr) and PQ/HLG HEIF/AVIF source decoding
//   - CPU HDR-to-SDR tone mapping
//   - The legacy Hdr2SdrRead() convenience path
//
// The raw source decoder intentionally does not tone map: it returns the
// original PQ/HLG samples (or linear Radiance floats) for GPU HDR-to-SDR.
// ============================================================================

namespace ImageHdr
{

/** @brief Transfer function of the source samples. */
enum TransferFunction {
    TRANSFER_SRGB = 0,
    TRANSFER_BT709,
    TRANSFER_LINEAR,
    TRANSFER_PQ,
    TRANSFER_HLG
};

/** @brief Tone mapping operator. */
enum ToneMapOperator {
    TONEMAP_BT2390 = 0,
    TONEMAP_REINHARD,
    TONEMAP_NONE
};

/**
 * @brief Tone mapping configuration.
 *
 * structSize must be 0 or sizeof(ToneMapOptions).  All fields are validated
 * by ValidateToneMapOptions(); the tone map entry points reject invalid
 * options with IMAGE_ERROR_INVALID_FORMAT.
 */
struct ToneMapOptions
{
    int   structSize;
    int   enabled;
    int   operatorType;    ///< ToneMapOperator value
    float targetNits;      ///< Diffuse white of the SDR output (default 100)
    float sourcePeakNits;  ///< 0 = auto (measure content), else 1..10000
    float exposure;        ///< Exposure compensation in stops
};

/** @brief Default options: enabled, BT.2390, 100 nits, auto peak, 0 stops. */
ToneMapOptions MakeDefaultToneMapOptions();

/**
 * @brief Validate an options struct.
 * @param options Options to check.
 * @param error   Optional; receives a human-readable reason on failure.
 * @return IMAGE_ERROR_OK when valid, IMAGE_ERROR_INVALID_FORMAT otherwise.
 */
int ValidateToneMapOptions(const ToneMapOptions& options, std::string* error);

/** @brief Options resolved from environment / imageConfig.txt / defaults. */
ToneMapOptions ResolveToneMapOptions();

/** @brief PQ (SMPTE ST 2084) code value in [0,1] to absolute nits. */
float PqToNits(float pq);

/** @brief Absolute nits to a PQ code value in [0,1]. */
float NitsToPq(float nits);

/**
 * @brief HLG signal to absolute nits for a neutral (R=G=B) sample.
 *
 * Uses the BT.2100 inverse OETF followed by an OOTF with gamma = 1.2 at the
 * supplied peak luminance.  For a 1000-nit peak, HlgToNits(0.75) ~= 203 nits.
 */
float HlgToNits(float hlg, float peakNits);

/** @brief Linear-light BT.2020 RGB to linear-light BT.709 RGB (in place). */
void Bt2020ToBt709(float& r, float& g, float& b);

/** @brief Linear sRGB in [0,1] to an 8-bit sRGB code value. */
uint8_t LinearToSrgb8(float linear);

/**
 * @brief Tone map 16-bit-per-channel HDR samples to 8-bit sRGB.
 *
 * @param src             Interleaved samples, srcChannels per pixel.
 * @param width           Image width in pixels.
 * @param height          Image height in pixels.
 * @param srcChannels     3 (RGB) or 4 (RGBA).
 * @param srcStride       Bytes per source row; 0 means tightly packed.
 * @param bitsPerChannel  Significant bits (e.g. 10, 12, 16); samples are
 *                        scaled by (1 << bitsPerChannel) - 1.
 * @param bt2020Primaries True when the source uses BT.2020 primaries.
 * @param transfer        TRANSFER_PQ or TRANSFER_HLG.
 * @param options         Tone mapping options.
 * @param dst             [out] Interleaved 8-bit output.
 * @param dstChannels     3 (RGB) or 4 (RGBA).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int ToneMapHdr2Sdr(const uint16_t* src, int width, int height, int srcChannels,
                   int srcStride, int bitsPerChannel, bool bt2020Primaries,
                   TransferFunction transfer, const ToneMapOptions& options,
                   uint8_t* dst, int dstChannels);

/**
 * @brief Tone map Radiance RGBE-decoded linear float pixels to 8-bit sRGB.
 *
 * 1.0 is treated as diffuse white (100 nits); values above that are tone
 * mapped instead of clipped.  Primaries are assumed to be BT.709, as is
 * conventional for Radiance files.
 *
 * @param src          Interleaved linear floats, srcChannels per pixel.
 * @param width        Image width in pixels.
 * @param height       Image height in pixels.
 * @param srcChannels  3 (RGB) or 4 (RGBA).
 * @param options      Tone mapping options.
 * @param dst          [out] Interleaved 8-bit output.
 * @param dstChannels  3 (RGB) or 4 (RGBA).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int ToneMapRadiance2Sdr(const float* src, int width, int height,
                        int srcChannels, const ToneMapOptions& options,
                        uint8_t* dst, int dstChannels);

/**
 * @brief SDR-to-HDR (PQ10) conversion configuration.
 *
 * structSize must be 0 or sizeof(Sdr2HdrOptions).  All fields are validated
 * by ValidateSdr2HdrOptions(); ConvertSdr2Hdr() rejects invalid options with
 * IMAGE_ERROR_INVALID_FORMAT.
 */
struct Sdr2HdrOptions
{
    int   structSize;
    int   enabled;           ///< 1 = convert, 0 = reject
    float sdrWhiteNits;      ///< SDR diffuse white (default 100)
    float diffuseWhiteNits;  ///< HDR diffuse white (default 203)
    float peakNits;          ///< HDR peak luminance (default 1000)
    float highlightKnee;     ///< Highlight knee in (0,1) (default 0.9)
    float highlightGamma;    ///< Highlight roll-off gamma (default 2.0)
};

/** @brief Default options: enabled, 100/203/1000 nits, knee 0.9, gamma 2.0. */
Sdr2HdrOptions MakeDefaultSdr2HdrOptions();

/**
 * @brief Validate SDR-to-HDR options.
 * @param options Options to check.
 * @param error   Optional; receives a human-readable reason on failure.
 * @return IMAGE_ERROR_OK when valid, IMAGE_ERROR_INVALID_FORMAT otherwise.
 */
int ValidateSdr2HdrOptions(const Sdr2HdrOptions& options, std::string* error);

/**
 * @brief Convert 8-bit sRGB/BT.709 SDR to packed HDR10 PQ10.
 *
 * The output is tightly packed RGB, three uint16 samples per pixel in
 * little-endian byte order, with values in the range 0..1023.  Rows are
 * stored top-down.  Allows 1 (gray), 3 (RGB) and 4 (RGBA) source channels.
 *
 * @param src         Interleaved 8-bit samples, srcChannels per pixel.
 * @param width       Image width in pixels.
 * @param height      Image height in pixels.
 * @param srcChannels 1 (gray), 3 (RGB) or 4 (RGBA).
 * @param srcStride   Bytes per source row; 0 means tightly packed.
 * @param options     SDR-to-HDR options.
 * @param dst         [out] Packed output, 3 uint16 LE per pixel (0..1023).
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int ConvertSdr2Hdr(const uint8_t* src, int width, int height, int srcChannels,
                   int srcStride, const Sdr2HdrOptions& options, uint8_t* dst);

/**
 * @brief Decoded HDR source that has not been tone mapped.
 *
 * PQ/HLG sources carry 16-bit integer samples in samples16.  Radiance sources
 * carry linear float samples in samplesFloat.
 */
struct Hdr2SdrSource
{
    int width = 0;
    int height = 0;
    int channels = 0;
    int bitsPerChannel = 0;
    int stride = 0;
    bool bt2020Primaries = false;
    TransferFunction transfer = TRANSFER_PQ;
    float sourcePeakNits = 0.0f;

    std::vector<uint16_t> samples16;
    std::vector<float> samplesFloat;

    bool IsLinear() const { return transfer == TRANSFER_LINEAR; }
    bool Valid() const;
};

/**
 * @brief Decode a PQ/HLG HEIF/AVIF or Radiance .hdr file without tone mapping.
 *
 * @param filename Path to the source file.
 * @param out      [out] Raw samples and metadata.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int ReadHdr2SdrSource(const char* filename, Hdr2SdrSource& out);
int ReadHdr2SdrSource(const std::string& filename, Hdr2SdrSource& out);

/**
 * @brief Last raw HDR source decode error for the calling thread.
 */
const char* LastHdr2SdrSourceError();

} // namespace ImageHdr

/**
 * @brief Read a Radiance .hdr file and tone map it to 8-bit RGB.
 *
 * @param filename Path to the .hdr file.
 * @param out      [out] Decoded 8-bit RGB pixels.
 * @return IMAGE_ERROR_OK on success, negative error code on failure.
 */
int Hdr2SdrRead(const char* filename, Image::ImageBuffer& out);

#endif // IMAGE_HDR_H
