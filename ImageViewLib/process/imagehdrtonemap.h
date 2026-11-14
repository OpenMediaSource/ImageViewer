#ifndef IMAGE_HDR_TONEMAP_H
#define IMAGE_HDR_TONEMAP_H

// ============================================================================
// HDR -> SDR tone mapping (internal helper, not public API).
//
// Converts high dynamic range pixels (PQ / HLG / Radiance linear) into 8-bit
// sRGB for the existing display path:
//
//   source sample -> linear light (nits) -> exposure
//                 -> tone map (BT.2390 EETF or Reinhard)
//                 -> BT.2020 -> BT.709 primaries
//                 -> sRGB OETF -> 8-bit
//
// The tone mapper is configured from (in priority order):
//
//   1. Environment variables  IMAGE_HDR_TONEMAP, IMAGE_HDR_TARGET_NITS,
//                             IMAGE_HDR_SOURCE_PEAK_NITS, IMAGE_HDR_EXPOSURE
//   2. Config file            imageConfig.txt (working directory)
//      Lines:                 hdrtonemap=bt2390
//                             hdrtargetnits=100
//                             hdrsourcepeaknits=0
//                             hdrexposure=0
//   3. Defaults               enabled, BT.2390, 100 nit target, auto peak
//
// sourcePeakNits == 0 means "measure the content" (see the tone map entry
// points).  The resolution runs once per process, matching the YUV color
// matrix resolver in imagecolormatrix.h.
// ============================================================================

#include <cstdint>
#include <string>

#include "imagedefines.h"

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
int ToneMapHdrToSdr(const uint16_t* src, int width, int height, int srcChannels,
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
int ToneMapRadianceToSdr(const float* src, int width, int height, int srcChannels,
                         const ToneMapOptions& options,
                         uint8_t* dst, int dstChannels);

} // namespace ImageHdr

#endif // IMAGE_HDR_TONEMAP_H
