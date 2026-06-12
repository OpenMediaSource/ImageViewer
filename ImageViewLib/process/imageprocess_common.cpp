#include "imageprocess_common.h"
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cassert>

namespace NsProcess
{

bool ValidateImage(const ConstImageBufferView& image)
{
    return image.data != nullptr && image.width > 0 && image.height > 0;
}

bool ValidateImage(const ImageBufferView& image)
{
    return image.data != nullptr && image.width > 0 && image.height > 0;
}

bool ValidateSameFormat(const ConstImageBufferView& src, const ImageBufferView& dst)
{
    if (!ValidateImage(src) || !ValidateImage(dst))
        return false;
    if (src.width != dst.width || src.height != dst.height)
        return false;
    if (src.format != dst.format)
        return false;
    return true;
}

int ClampInt(int value, int minValue, int maxValue)
{
    return std::max(minValue, std::min(value, maxValue));
}

unsigned char ClampToByte(double value)
{
    if (value < 0.0) return 0;
    if (value > 255.0) return 255;
    return static_cast<unsigned char>(value);
}

NsPixel::PixValue MakePixel(unsigned char x, unsigned char y, unsigned char z, unsigned char a)
{
    NsPixel::PixValue pv;
    pv.x = x;
    pv.y = y;
    pv.z = z;
    pv.a = a;
    return pv;
}

static bool IsInBounds(const ConstImageBufferView& image, int x, int y)
{
    return x >= 0 && x < image.width && y >= 0 && y < image.height;
}

static bool IsInBounds(const ImageBufferView& image, int x, int y)
{
    return x >= 0 && x < image.width && y >= 0 && y < image.height;
}

NsPixel::PixValue ReadPixel(const ConstImageBufferView& image, int x, int y, BorderMode borderMode, unsigned char fillValue)
{
    NsPixel::PixValue pv;
    std::memset(&pv, 0, sizeof(pv));

    int cx = x;
    int cy = y;

    if (!IsInBounds(image, cx, cy))
    {
        if (borderMode == BorderMode::Constant)
        {
            pv.x = pv.y = pv.z = fillValue;
            return pv;
        }
        cx = ClampInt(cx, 0, image.width - 1);
        cy = ClampInt(cy, 0, image.height - 1);
    }

    NsPixel::PixPos pos;
    pos.x = static_cast<unsigned int>(cx);
    pos.y = static_cast<unsigned int>(cy);
    NsPixel::getPixValueByFormat(const_cast<unsigned char*>(image.data),
                                  static_cast<unsigned int>(image.width),
                                  static_cast<unsigned int>(image.height),
                                  pv, pos, image.format);
    return pv;
}

void WritePixel(ImageBufferView& image, int x, int y, const NsPixel::PixValue& value)
{
    if (!IsInBounds(image, x, y))
        return;
    NsPixel::PixPos pos;
    pos.x = static_cast<unsigned int>(x);
    pos.y = static_cast<unsigned int>(y);
    NsPixel::setPixValueByFormat(image.data,
                                  static_cast<unsigned int>(image.width),
                                  static_cast<unsigned int>(image.height),
                                  const_cast<NsPixel::PixValue&>(value), pos, image.format);
}

NsPixel::PixValue SampleNearest(const ConstImageBufferView& image, float x, float y, BorderMode borderMode, unsigned char fillValue)
{
    int ix = static_cast<int>(std::round(x));
    int iy = static_cast<int>(std::round(y));
    return ReadPixel(image, ix, iy, borderMode, fillValue);
}

NsPixel::PixValue SampleBilinear(const ConstImageBufferView& image, float x, float y, BorderMode borderMode, unsigned char fillValue)
{
    int ix = static_cast<int>(std::floor(x));
    int iy = static_cast<int>(std::floor(y));
    float fx = x - ix;
    float fy = y - iy;

    NsPixel::PixValue p00 = ReadPixel(image, ix,     iy,     borderMode, fillValue);
    NsPixel::PixValue p10 = ReadPixel(image, ix + 1, iy,     borderMode, fillValue);
    NsPixel::PixValue p01 = ReadPixel(image, ix,     iy + 1, borderMode, fillValue);
    NsPixel::PixValue p11 = ReadPixel(image, ix + 1, iy + 1, borderMode, fillValue);

    NsPixel::PixValue result;
    result.x = ClampToByte((p00.x * (1-fx) + p10.x * fx) * (1-fy) + (p01.x * (1-fx) + p11.x * fx) * fy);
    result.y = ClampToByte((p00.y * (1-fx) + p10.y * fx) * (1-fy) + (p01.y * (1-fx) + p11.y * fx) * fy);
    result.z = ClampToByte((p00.z * (1-fx) + p10.z * fx) * (1-fy) + (p01.z * (1-fx) + p11.z * fx) * fy);
    result.a = ClampToByte((p00.a * (1-fx) + p10.a * fx) * (1-fy) + (p01.a * (1-fx) + p11.a * fx) * fy);
    return result;
}

NsPixel::PixValue SampleBicubic(const ConstImageBufferView& image, float x, float y, BorderMode borderMode, unsigned char fillValue)
{
    int ix = static_cast<int>(std::floor(x));
    int iy = static_cast<int>(std::floor(y));
    float fx = x - ix;
    float fy = y - iy;

    auto cubicWeight = [](float t) -> float {
        float at = std::fabs(t);
        float at2 = at * at;
        float at3 = at2 * at;
        if (at < 1.0f) return 1.5f * at3 - 2.5f * at2 + 1.0f;
        if (at < 2.0f) return -0.5f * at3 + 2.5f * at2 - 4.0f * at + 2.0f;
        return 0.0f;
    };

    double xValue = 0.0;
    double yValue = 0.0;
    double zValue = 0.0;
    double aValue = 0.0;

    for (int sy = -1; sy <= 2; ++sy)
    {
        for (int sx = -1; sx <= 2; ++sx)
        {
            float wx = cubicWeight(sx - fx);
            float wy = cubicWeight(sy - fy);
            float w = wx * wy;
            if (std::fabs(w) < 1e-6f) continue;

            NsPixel::PixValue p = ReadPixel(image, ix + sx, iy + sy, borderMode, fillValue);
            xValue += p.x * w;
            yValue += p.y * w;
            zValue += p.z * w;
            aValue += p.a * w;
        }
    }

    NsPixel::PixValue result;
    result.x = ClampToByte(xValue);
    result.y = ClampToByte(yValue);
    result.z = ClampToByte(zValue);
    result.a = ClampToByte(aValue);
    return result;
}

NsPixel::PixValue SampleImage(const ConstImageBufferView& image, float x, float y, Interpolation interpolation, BorderMode borderMode, unsigned char fillValue)
{
    switch (interpolation)
    {
    case Interpolation::Nearest:
        return SampleNearest(image, x, y, borderMode, fillValue);
    case Interpolation::Bilinear:
        return SampleBilinear(image, x, y, borderMode, fillValue);
    case Interpolation::Bicubic:
        return SampleBicubic(image, x, y, borderMode, fillValue);
    default:
        return SampleBilinear(image, x, y, borderMode, fillValue);
    }
}

} // namespace NsProcess