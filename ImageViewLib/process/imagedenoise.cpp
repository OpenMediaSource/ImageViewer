#include <algorithm>
#include <cstring>
#include <cmath>
#include "imagedenoise.h"
#include "imageprocess_common.h"

namespace NsProcess
{

static void ApplyAverage(const ConstImageBufferView& src, ImageBufferView& dst, int kernelSize, BorderMode borderMode)
{
    int halfK = kernelSize / 2;
    float invK = 1.0f / static_cast<float>(kernelSize * kernelSize);

    for (int y = 0; y < src.height; ++y)
    {
        for (int x = 0; x < src.width; ++x)
        {
            double sumX = 0.0, sumY = 0.0, sumZ = 0.0, sumA = 0.0;
            for (int ky = -halfK; ky <= halfK; ++ky)
            {
                for (int kx = -halfK; kx <= halfK; ++kx)
                {
                    NsPixel::PixValue p = ReadPixel(src, x + kx, y + ky, borderMode);
                    sumX += p.x;
                    sumY += p.y;
                    sumZ += p.z;
                    sumA += p.a;
                }
            }
            NsPixel::PixValue result;
            result.x = ClampToByte(sumX * invK);
            result.y = ClampToByte(sumY * invK);
            result.z = ClampToByte(sumZ * invK);
            result.a = ClampToByte(sumA * invK);
            WritePixel(dst, x, y, result);
        }
    }
}

static void ApplyGaussian(const ConstImageBufferView& src, ImageBufferView& dst, int kernelSize, BorderMode borderMode)
{
    int halfK = kernelSize / 2;

    auto gaussianWeight = [](int dx, int dy) -> float {
        float sigma = 1.0f;
        float invSigma2 = -0.5f / (sigma * sigma);
        return std::exp(invSigma2 * static_cast<float>(dx * dx + dy * dy));
    };

    float totalWeight = 0.0f;
    for (int ky = -halfK; ky <= halfK; ++ky)
        for (int kx = -halfK; kx <= halfK; ++kx)
            totalWeight += gaussianWeight(kx, ky);

    for (int y = 0; y < src.height; ++y)
    {
        for (int x = 0; x < src.width; ++x)
        {
            double sumX = 0.0, sumY = 0.0, sumZ = 0.0, sumA = 0.0;
            for (int ky = -halfK; ky <= halfK; ++ky)
            {
                for (int kx = -halfK; kx <= halfK; ++kx)
                {
                    float w = gaussianWeight(kx, ky) / totalWeight;
                    NsPixel::PixValue p = ReadPixel(src, x + kx, y + ky, borderMode);
                    sumX += p.x * w;
                    sumY += p.y * w;
                    sumZ += p.z * w;
                    sumA += p.a * w;
                }
            }
            NsPixel::PixValue result;
            result.x = ClampToByte(sumX);
            result.y = ClampToByte(sumY);
            result.z = ClampToByte(sumZ);
            result.a = ClampToByte(sumA);
            WritePixel(dst, x, y, result);
        }
    }
}

static unsigned char ChannelMedian(unsigned char values[], int count)
{
    std::sort(values, values + count);
    return values[count / 2];
}

static void ApplyMedian(const ConstImageBufferView& src, ImageBufferView& dst, int kernelSize, BorderMode borderMode)
{
    int halfK = kernelSize / 2;
    int count = kernelSize * kernelSize;

    for (int y = 0; y < src.height; ++y)
    {
        for (int x = 0; x < src.width; ++x)
        {
            unsigned char* valuesX = new unsigned char[count];
            unsigned char* valuesY = new unsigned char[count];
            unsigned char* valuesZ = new unsigned char[count];
            unsigned char* valuesA = new unsigned char[count];
            int idx = 0;

            for (int ky = -halfK; ky <= halfK; ++ky)
            {
                for (int kx = -halfK; kx <= halfK; ++kx)
                {
                    NsPixel::PixValue p = ReadPixel(src, x + kx, y + ky, borderMode);
                    valuesX[idx] = p.x;
                    valuesY[idx] = p.y;
                    valuesZ[idx] = p.z;
                    valuesA[idx] = p.a;
                    ++idx;
                }
            }

            NsPixel::PixValue result;
            result.x = ChannelMedian(valuesX, count);
            result.y = ChannelMedian(valuesY, count);
            result.z = ChannelMedian(valuesZ, count);
            result.a = ChannelMedian(valuesA, count);
            WritePixel(dst, x, y, result);

            delete[] valuesX;
            delete[] valuesY;
            delete[] valuesZ;
            delete[] valuesA;
        }
    }
}

int DenoiseImage(const ConstImageBufferView& src, ImageBufferView& dst, const DenoiseOptions& options)
{
    if (!ValidateImage(src) || !ValidateImage(dst))
        return -1;
    if (src.format != dst.format)
        return -1;
    if (src.width != dst.width || src.height != dst.height)
        return -1;

    int ks = options.kernelSize;
    if (ks < 3) ks = 3;
    if (ks % 2 == 0) ks += 1;  // ensure odd

    DenoiseOptions effective = options;
    effective.kernelSize = ks;

    switch (effective.algorithm)
    {
    case DenoiseAlgorithm::Average:
        ApplyAverage(src, dst, effective.kernelSize, effective.borderMode);
        break;
    case DenoiseAlgorithm::Gaussian:
        ApplyGaussian(src, dst, effective.kernelSize, effective.borderMode);
        break;
    case DenoiseAlgorithm::Median:
        ApplyMedian(src, dst, effective.kernelSize, effective.borderMode);
        break;
    default:
        return -1;
    }

    return 0;
}

} // namespace NsProcess