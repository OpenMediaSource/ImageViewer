#include "imagescale.h"
#include "imageprocess_common.h"

namespace NsProcess
{

int ScaleImage(const ConstImageBufferView& src, ImageBufferView& dst, const ScaleOptions& options)
{
    if (!ValidateImage(src) || !ValidateImage(dst))
        return -1;
    if (src.format != dst.format)
        return -1;

    float scaleX = static_cast<float>(src.width) / static_cast<float>(dst.width);
    float scaleY = static_cast<float>(src.height) / static_cast<float>(dst.height);

    for (int y = 0; y < dst.height; ++y)
    {
        for (int x = 0; x < dst.width; ++x)
        {
            float srcX = (x + 0.5f) * scaleX - 0.5f;
            float srcY = (y + 0.5f) * scaleY - 0.5f;
            NsPixel::PixValue value = SampleImage(src, srcX, srcY, options.interpolation, options.borderMode);
            WritePixel(dst, x, y, value);
        }
    }

    return 0;
}

} // namespace NsProcess
