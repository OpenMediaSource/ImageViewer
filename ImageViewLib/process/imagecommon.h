#ifndef IMAGEPROCESS_COMMON_H
#define IMAGEPROCESS_COMMON_H

#include "imageprocess.h"
#include "imagepixel.h"

namespace ImageProcess
{
    bool ValidateImage(const ImageBufferView& image);
    bool ValidateSameFormat(const ImageBufferView& src, const ImageBufferView& dst);

    int ClampInt(int value, int minValue, int maxValue);
    unsigned char ClampToByte(double value);

    Pixel::PixValue MakePixel(unsigned char x, unsigned char y, unsigned char z, unsigned char a);
    Pixel::PixValue ReadPixel(const ImageBufferView& image, int x, int y, BorderMode borderMode, unsigned char fillValue = 0);
    void WritePixel(ImageBufferView& image, int x, int y, const Pixel::PixValue& value);

    Pixel::PixValue SampleNearest(const ImageBufferView& image, float x, float y, BorderMode borderMode, unsigned char fillValue = 0);
    Pixel::PixValue SampleBilinear(const ImageBufferView& image, float x, float y, BorderMode borderMode, unsigned char fillValue = 0);
    Pixel::PixValue SampleBicubic(const ImageBufferView& image, float x, float y, BorderMode borderMode, unsigned char fillValue = 0);
    Pixel::PixValue SampleImage(const ImageBufferView& image, float x, float y, Interpolation interpolation, BorderMode borderMode, unsigned char fillValue = 0);
}

#endif // IMAGEPROCESS_COMMON_H
