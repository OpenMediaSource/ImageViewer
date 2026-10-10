#ifndef IMAGEEVAL_H
#define IMAGEEVAL_H

#include <cstddef>
#include <cstdint>

// ============================================================================
// Image evaluation metrics (pure 8-bit pixel buffers, no library deps).
// ============================================================================
namespace ImageUtils
{
    /**
     * @brief Per-channel 256-bin histogram of an 8-bit image.
     *
     * bins[c][v] holds the pixel count of value v in channel c. Channels are
     * interleaved (R,G,B,A / Y,U,V,A order as laid out in memory). Alpha is
     * counted like any other channel; callers that do not want it simply
     * ignore channel index 3.
     */
    struct ImageHistogram
    {
        static constexpr int kBins = 256;        // 8-bit bin count
        static constexpr int kMaxChannels = 4;   // R,G,B,A

        uint32_t bins[kMaxChannels][kBins] = {}; // per-channel counts
        int channels = 0;                        // valid channel count (1..4)
        uint32_t maxCount = 0;                   // max bin over counted channels

        /** @brief Clear counts and metadata (also called by CalcImageHistogram). */
        void reset()
        {
            *this = ImageHistogram();
        }
    };

    /**
     * @brief Compute a per-channel 256-bin histogram of an 8-bit pixel buffer.
     *
     * The buffer must be row-major, tightly packed (no row padding) with
     * `channels` interleaved bytes per pixel. `out` is reset internally,
     * so it does not need to be zeroed by the caller.
     *
     * @param data      Pixel buffer (must have width*height*channels bytes).
     * @param width     Image width in pixels (> 0).
     * @param height    Image height in pixels (> 0).
     * @param channels  Channels per pixel, 1..4.
     * @param out       [out] Destination histogram (must be non-null).
     * @return 0 on success, -1 on invalid arguments.
     */
    int CalcImageHistogram(const unsigned char* data, int width, int height,
                           int channels, ImageHistogram* out);

    /**
     * @brief Compute the PSNR (dB) between two equal-length 8-bit buffers.
     *
     * MSE is taken over raw bytes (all channels pooled); the peak value is
     * fixed at 255. The 64-bit accumulator is safe for any buffer that can
     * realistically be held in memory (diff² * bytes << 2^64).
     *
     * @param dataA     First buffer (must be non-null when byteCount > 0).
     * @param dataB     Second buffer (must be non-null when byteCount > 0).
     * @param byteCount Buffer length in bytes (> 0).
     * @param outMse    [out] Optional: receives the mean squared error.
     * @return PSNR in dB; +infinity when the buffers are identical (MSE 0);
     *         -1.0 on invalid arguments (outMse then receives -1.0 too).
     */
    double CalcPSNR(const unsigned char* dataA, const unsigned char* dataB,
                    size_t byteCount, double* outMse = nullptr);
};
#endif // IMAGEEVAL_H
