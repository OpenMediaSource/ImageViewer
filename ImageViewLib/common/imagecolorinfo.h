#ifndef __IMAGE_COLOR_INFO_H__
#define __IMAGE_COLOR_INFO_H__

namespace Image
{

/**
 * @brief Lightweight NCLX / HDR color description for high-bit-depth I/O.
 *
 * Kept separate from ImageBuffer so generic pixel buffers stay small.  A
 * decoder may fill it on read; an encoder may consume it on write.  Zero
 * values mean "unspecified" and let the writer fall back to BT.709 SDR.
 */
struct ImageColorInfo
{
    int transferCode = 0;          // NCLX transfer_characteristics
    int colorPrimaries = 0;        // NCLX color_primaries
    int matrixCoefficients = 0;    // NCLX matrix_coefficients
    bool fullRange = false;
    bool bt2020Primaries = false;
    float sourcePeakNits = 0.0f;   // MaxCLL or ST 2086 mastering peak
    unsigned maxContentLightLevel = 0;
    unsigned maxPicAverageLightLevel = 0;
    double maxDisplayMasteringLuminance = 0.0;
    double minDisplayMasteringLuminance = 0.0;
};

} // namespace Image

#endif // __IMAGE_COLOR_INFO_H__
