#include <cmath>
#include <limits>

#include "imageeval.h"

namespace ImageUtils
{
    int CalcImageHistogram(const unsigned char* data, int width, int height,
                           int channels, ImageHistogram* out)
    {
        if (out == nullptr || data == nullptr || width <= 0 || height <= 0 ||
            channels <= 0 || channels > ImageHistogram::kMaxChannels)
        {
            return -1;
        }

        out->reset();
        out->channels = channels;

        const size_t total = static_cast<size_t>(width) *
                             static_cast<size_t>(height);
        for (size_t i = 0; i < total; ++i)
        {
            const unsigned char* px = data + i * static_cast<size_t>(channels);
            for (int c = 0; c < channels; ++c)
            {
                ++out->bins[c][px[c]];
            }
        }

        uint32_t maxCount = 0;
        for (int c = 0; c < channels; ++c)
        {
            for (int v = 0; v < ImageHistogram::kBins; ++v)
            {
                if (out->bins[c][v] > maxCount)
                    maxCount = out->bins[c][v];
            }
        }
        out->maxCount = maxCount;
        return 0;
    }

    double CalcPSNR(const unsigned char* dataA, const unsigned char* dataB,
                    size_t byteCount, double* outMse)
    {
        if (outMse != nullptr)
            *outMse = -1.0;
        if (dataA == nullptr || dataB == nullptr || byteCount == 0)
            return -1.0;

        unsigned long long acc = 0;
        for (size_t i = 0; i < byteCount; ++i)
        {
            const int d = static_cast<int>(dataA[i]) - static_cast<int>(dataB[i]);
            acc += static_cast<unsigned long long>(d) *
                   static_cast<unsigned long long>(d);
        }

        const double mse = static_cast<double>(acc) /
                           static_cast<double>(byteCount);
        if (outMse != nullptr)
            *outMse = mse;
        if (mse == 0.0)
            return std::numeric_limits<double>::infinity();

        const double peak = 255.0;
        return 10.0 * std::log10(peak * peak / mse);
    }
}
