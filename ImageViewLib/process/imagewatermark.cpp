#include "imageprocess.h"
#include "imagecommon.h"
#include "imagewatermarkfont.h"

#include "imageformat.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <new>
#include <vector>

namespace ImageProcess
{
namespace
{
    constexpr float kPi = 3.14159265358979323846f;
    constexpr int kMaxTextLength = 128;
    constexpr int kMaxMaskHeight = 512;
    constexpr int kMaxTargetHeight = 4096;
    constexpr int kMinTargetHeight = 8;

    bool IsSupportedFormat(int format)
    {
        return format == Format::IMAGE_FORMAT_RGB24 ||
            format == Format::IMAGE_FORMAT_RGBA;
    }

    bool IsPrintableAscii(const std::string& text)
    {
        for (unsigned char ch : text)
        {
            if (ch < 0x20 || ch > 0x7e)
                return false;
        }
        return true;
    }

    bool IsFiniteInRange(float value, float minValue, float maxValue)
    {
        return std::isfinite(value) && value >= minValue && value <= maxValue;
    }

    bool ValidateOptions(const WatermarkOptions& options)
    {
        if (options.text.empty() ||
            static_cast<int>(options.text.size()) > kMaxTextLength)
        {
            return false;
        }
        if (!IsPrintableAscii(options.text))
            return false;
        if (options.fontPixelHeight < 8 || options.fontPixelHeight > 512)
            return false;
        for (int i = 0; i < 3; ++i)
        {
            if (!IsFiniteInRange(options.color[i], 0.0f, 1.0f))
                return false;
        }
        if (!std::isfinite(options.opacity) ||
            options.opacity <= 0.0f || options.opacity > 1.0f)
        {
            return false;
        }
        if (!IsFiniteInRange(options.centerX, 0.0f, 1.0f) ||
            !IsFiniteInRange(options.centerY, 0.0f, 1.0f))
        {
            return false;
        }
        if (!std::isfinite(options.height) ||
            options.height < 0.0f || options.height > 1.0f)
        {
            return false;
        }
        if (!std::isfinite(options.rotationDegrees))
            return false;
        if (!std::isfinite(options.tileSpacing) ||
            options.tileSpacing < 0.0f)
        {
            return false;
        }
        return true;
    }

    const unsigned char* GlyphFor(unsigned char ch)
    {
        if (ch >= 'a' && ch <= 'z')
            ch = static_cast<unsigned char>(ch - 'a' + 'A');
        if (ch < 0x20 || ch > 0x7e)
            ch = '?';
        return WatermarkFont::kGlyphs[ch - 0x20];
    }

    float GlyphCoverage(const unsigned char* glyph, float x, float y)
    {
        if (x < -1.0f || x > WatermarkFont::kGlyphColumns ||
            y < -1.0f || y > WatermarkFont::kGlyphRows)
        {
            return 0.0f;
        }

        const int x0 = static_cast<int>(std::floor(x));
        const int y0 = static_cast<int>(std::floor(y));
        const float fx = x - static_cast<float>(x0);
        const float fy = y - static_cast<float>(y0);

        const auto sample = [&](int sx, int sy) -> float {
            if (sx < 0 || sx >= WatermarkFont::kGlyphColumns ||
                sy < 0 || sy >= WatermarkFont::kGlyphRows)
            {
                return 0.0f;
            }
            return (glyph[sx] & (1u << sy)) ? 255.0f : 0.0f;
        };

        const float top = sample(x0, y0) * (1.0f - fx) +
            sample(x0 + 1, y0) * fx;
        const float bottom = sample(x0, y0 + 1) * (1.0f - fx) +
            sample(x0 + 1, y0 + 1) * fx;
        return top * (1.0f - fy) + bottom * fy;
    }

    bool BuildTextMask(const std::string& text, int maskHeight,
        int& maskWidth, std::vector<unsigned char>& mask)
    {
        const float scaleY = static_cast<float>(maskHeight) /
            static_cast<float>(WatermarkFont::kGlyphRows);
        const int glyphWidth = std::max(1,
            static_cast<int>(std::lround(
                static_cast<float>(WatermarkFont::kGlyphColumns) * scaleY)));
        const int advance = std::max(1,
            static_cast<int>(std::lround(
                6.0f * scaleY)));
        const int count = static_cast<int>(text.size());

        maskWidth = advance * (count - 1) + glyphWidth;
        if (maskWidth <= 0)
            return false;

        const std::size_t maskBytes =
            static_cast<std::size_t>(maskWidth) *
            static_cast<std::size_t>(maskHeight);
        mask.assign(maskBytes, 0);

        const float scaleX = static_cast<float>(glyphWidth) /
            static_cast<float>(WatermarkFont::kGlyphColumns);

        for (int index = 0; index < count; ++index)
        {
            const unsigned char* glyph = GlyphFor(
                static_cast<unsigned char>(text[index]));
            const int originX = index * advance;

            for (int y = 0; y < maskHeight; ++y)
            {
                const float gy = (static_cast<float>(y) + 0.5f) /
                    scaleY - 0.5f;
                const std::size_t rowOffset =
                    static_cast<std::size_t>(y) *
                    static_cast<std::size_t>(maskWidth) +
                    static_cast<std::size_t>(originX);

                for (int x = 0; x < glyphWidth; ++x)
                {
                    const float gx = (static_cast<float>(x) + 0.5f) /
                        scaleX - 0.5f;
                    mask[rowOffset + static_cast<std::size_t>(x)] =
                        ClampToByte(GlyphCoverage(glyph, gx, gy));
                }
            }
        }
        return true;
    }

    unsigned char SampleMask(const std::vector<unsigned char>& mask,
        int width, int height, float x, float y)
    {
        if (x < 0.0f || y < 0.0f ||
            x > static_cast<float>(width - 1) ||
            y > static_cast<float>(height - 1))
        {
            return 0;
        }

        const int x0 = static_cast<int>(std::floor(x));
        const int y0 = static_cast<int>(std::floor(y));
        const int x1 = std::min(x0 + 1, width - 1);
        const int y1 = std::min(y0 + 1, height - 1);
        const float fx = x - static_cast<float>(x0);
        const float fy = y - static_cast<float>(y0);

        const auto sample = [&](int sx, int sy) -> float {
            return static_cast<float>(
                mask[static_cast<std::size_t>(sy) *
                    static_cast<std::size_t>(width) +
                    static_cast<std::size_t>(sx)]);
        };

        const float top = sample(x0, y0) * (1.0f - fx) +
            sample(x1, y0) * fx;
        const float bottom = sample(x0, y1) * (1.0f - fx) +
            sample(x1, y1) * fx;
        return ClampToByte(top * (1.0f - fy) + bottom * fy);
    }

    float WrapCoordinate(float value, float period)
    {
        float wrapped = std::fmod(value, period);
        if (wrapped < 0.0f)
            wrapped += period;
        return wrapped;
    }
}

int WatermarkImage(const ImageBufferView& src, ImageBufferView& dst,
    const WatermarkOptions& options)
{
    if (!ValidateImage(src) || !ValidateImage(dst))
        return -1;
    if (src.width != dst.width || src.height != dst.height)
        return -1;
    if (src.format != dst.format || !IsSupportedFormat(src.format))
        return -1;
    if (!ValidateOptions(options))
        return -1;

    const int channels = (src.format == Format::IMAGE_FORMAT_RGBA) ? 4 : 3;
    const float requestedHeight = options.height > 0.0f
        ? options.height * static_cast<float>(src.height)
        : static_cast<float>(options.fontPixelHeight);
    const int targetHeight = std::max(kMinTargetHeight,
        std::min(kMaxTargetHeight,
            static_cast<int>(std::lround(requestedHeight))));
    const int maskHeight = std::min(targetHeight, kMaxMaskHeight);

    int maskWidth = 0;
    std::vector<unsigned char> mask;
    try
    {
        if (!BuildTextMask(options.text, maskHeight, maskWidth, mask))
            return -1;
    }
    catch (const std::bad_alloc&)
    {
        return -1;
    }

    const float scale = static_cast<float>(targetHeight) /
        static_cast<float>(maskHeight);
    const float textWidth = static_cast<float>(maskWidth) * scale;
    const float textHeight = static_cast<float>(maskHeight) * scale;
    const float spacing = options.tileSpacing *
        static_cast<float>(targetHeight);
    const float cellWidth = textWidth + spacing;
    const float cellHeight = textHeight + spacing;

    if (textWidth <= 0.0f || textHeight <= 0.0f ||
        (options.tile && (cellWidth <= 0.0f || cellHeight <= 0.0f)))
    {
        return -1;
    }

    const float radians = options.rotationDegrees * kPi / 180.0f;
    const float cosValue = std::cos(radians);
    const float sinValue = std::sin(radians);
    const float centerX = options.centerX *
        static_cast<float>(src.width);
    const float centerY = options.centerY *
        static_cast<float>(src.height);

    const std::size_t rowBytes =
        static_cast<std::size_t>(src.width) *
        static_cast<std::size_t>(channels);

    for (int y = 0; y < src.height; ++y)
    {
        const std::size_t rowOffset =
            static_cast<std::size_t>(y) * rowBytes;
        for (int x = 0; x < src.width; ++x)
        {
            const std::size_t offset = rowOffset +
                static_cast<std::size_t>(x) *
                static_cast<std::size_t>(channels);
            const float dx = static_cast<float>(x) + 0.5f - centerX;
            const float dy = static_cast<float>(y) + 0.5f - centerY;

            float localX = cosValue * dx + sinValue * dy;
            float localY = -sinValue * dx + cosValue * dy;

            if (options.tile)
            {
                localX = WrapCoordinate(localX + cellWidth * 0.5f,
                    cellWidth) - cellWidth * 0.5f;
                localY = WrapCoordinate(localY + cellHeight * 0.5f,
                    cellHeight) - cellHeight * 0.5f;
            }

            const float maskX = (localX / textWidth + 0.5f) *
                static_cast<float>(maskWidth) - 0.5f;
            const float maskY = (localY / textHeight + 0.5f) *
                static_cast<float>(maskHeight) - 0.5f;
            const unsigned char coverage = SampleMask(mask, maskWidth,
                maskHeight, maskX, maskY);

            if (coverage == 0)
            {
                for (int c = 0; c < channels; ++c)
                    dst.data[offset + static_cast<std::size_t>(c)] =
                        src.data[offset + static_cast<std::size_t>(c)];
                continue;
            }

            const float alpha = (static_cast<float>(coverage) / 255.0f) *
                options.opacity;
            for (int c = 0; c < 3; ++c)
            {
                const float sourceValue = static_cast<float>(
                    src.data[offset + static_cast<std::size_t>(c)]);
                const float colorValue = options.color[c] * 255.0f;
                dst.data[offset + static_cast<std::size_t>(c)] =
                    ClampToByte(sourceValue * (1.0f - alpha) +
                        colorValue * alpha);
            }
            if (channels == 4)
            {
                dst.data[offset + 3] = src.data[offset + 3];
            }
        }
    }

    return 0;
}
}
