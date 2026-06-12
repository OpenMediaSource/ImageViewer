#ifndef IMAGEPROCESS_COMMON_H
#define IMAGEPROCESS_COMMON_H

#include "imageprocess.h"
#include "imagepixel.h"

namespace NsProcess
{
    bool ValidateImage(const ConstImageBufferView& image);
    bool ValidateImage(const ImageBufferView& image);
    bool ValidateSameFormat(const ConstImageBufferView& src, const ImageBufferView& dst);

    int ClampInt(int value, int minValue, int maxValue);
    unsigned char ClampToByte(double value);

    NsPixel::PixValue MakePixel(unsigned char x, unsigned char y, unsigned char z, unsigned char a);
    NsPixel::PixValue ReadPixel(const ConstImageBufferView& image, int x, int y, BorderMode borderMode, unsigned char fillValue = 0);
    void WritePixel(ImageBufferView& image, int x, int y, const NsPixel::PixValue& value);

    NsPixel::PixValue SampleNearest(const ConstImageBufferView& image, float x, float y, BorderMode borderMode, unsigned char fillValue = 0);
    NsPixel::PixValue SampleBilinear(const ConstImageBufferView& image, float x, float y, BorderMode borderMode, unsigned char fillValue = 0);
    NsPixel::PixValue SampleBicubic(const ConstImageBufferView& image, float x, float y, BorderMode borderMode, unsigned char fillValue = 0);
    NsPixel::PixValue SampleImage(const ConstImageBufferView& image, float x, float y, Interpolation interpolation, BorderMode borderMode, unsigned char fillValue = 0);
}

#endif // IMAGEPROCESS_COMMON_H
