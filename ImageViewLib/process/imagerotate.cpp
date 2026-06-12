#include "imagerotate.h"
#include "imageprocess_common.h"
#include <cmath>

namespace NsProcess
{

static int NormalizeRightAngle(float angleDegrees)
{
    int angle = static_cast<int>(std::round(angleDegrees));
    angle %= 360;
    if (angle < 0) angle += 360;
    return angle;
}

static bool IsRightAngle(float angleDegrees)
{
    int angle = NormalizeRightAngle(angleDegrees);
    return angle == 0 || angle == 90 || angle == 180 || angle == 270;
}

static int RotateRightAngle(const ConstImageBufferView& src, ImageBufferView& dst, int angle)
{
    if (angle == 0)
    {
        if (src.width != dst.width || src.height != dst.height)
            return -1;
        for (int y = 0; y < src.height; ++y)
            for (int x = 0; x < src.width; ++x)
                WritePixel(dst, x, y, ReadPixel(src, x, y, BorderMode::Clamp));
        return 0;
    }

    if (angle == 180)
    {
        if (src.width != dst.width || src.height != dst.height)
            return -1;
        for (int y = 0; y < src.height; ++y)
            for (int x = 0; x < src.width; ++x)
                WritePixel(dst, src.width - 1 - x, src.height - 1 - y, ReadPixel(src, x, y, BorderMode::Clamp));
        return 0;
    }

    if (src.width != dst.height || src.height != dst.width)
        return -1;

    if (angle == 90)
    {
        for (int y = 0; y < src.height; ++y)
            for (int x = 0; x < src.width; ++x)
                WritePixel(dst, src.height - 1 - y, x, ReadPixel(src, x, y, BorderMode::Clamp));
        return 0;
    }

    if (angle == 270)
    {
        for (int y = 0; y < src.height; ++y)
            for (int x = 0; x < src.width; ++x)
                WritePixel(dst, y, src.width - 1 - x, ReadPixel(src, x, y, BorderMode::Clamp));
        return 0;
    }

    return -1;
}

int RotateImage(const ConstImageBufferView& src, ImageBufferView& dst, const RotateOptions& options)
{
    if (!ValidateImage(src) || !ValidateImage(dst))
        return -1;
    if (src.format != dst.format)
        return -1;

    if (IsRightAngle(options.angleDegrees))
        return RotateRightAngle(src, dst, NormalizeRightAngle(options.angleDegrees));

    const float pi = 3.14159265358979323846f;
    float radians = -options.angleDegrees * pi / 180.0f;
    float cosA = std::cos(radians);
    float sinA = std::sin(radians);

    float srcCenterX = (src.width - 1) * 0.5f;
    float srcCenterY = (src.height - 1) * 0.5f;
    float dstCenterX = (dst.width - 1) * 0.5f;
    float dstCenterY = (dst.height - 1) * 0.5f;

    for (int y = 0; y < dst.height; ++y)
    {
        for (int x = 0; x < dst.width; ++x)
        {
            float dx = x - dstCenterX;
            float dy = y - dstCenterY;
            float srcX = cosA * dx - sinA * dy + srcCenterX;
            float srcY = sinA * dx + cosA * dy + srcCenterY;

            NsPixel::PixValue value = SampleImage(src, srcX, srcY, options.interpolation,
                                                  options.borderMode, options.fillValue);
            WritePixel(dst, x, y, value);
        }
    }

    return 0;
}

} // namespace NsProcess
