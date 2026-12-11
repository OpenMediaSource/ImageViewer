#ifndef IMAGEPROCESS_H
#define IMAGEPROCESS_H

#include <string>

namespace ImageProcess
{
    struct ImageBufferView
    {
        unsigned char* data = nullptr;
        int width = 0;
        int height = 0;
        int format = 0;
    };

    enum class BorderMode
    {
        Clamp,
        Constant
    };

    enum class Interpolation
    {
        Nearest,
        Bilinear,
        Bicubic
    };

    enum class DenoiseAlgorithm
    {
        Average,
        Gaussian,
        Median
    };

    struct ScaleOptions
    {
        Interpolation interpolation = Interpolation::Bilinear;
        BorderMode borderMode = BorderMode::Clamp;
    };

    struct RotateOptions
    {
        float angleDegrees = 0.0f;
        Interpolation interpolation = Interpolation::Bilinear;
        BorderMode borderMode = BorderMode::Clamp;
        unsigned char fillValue = 0;
    };

    struct DenoiseOptions
    {
        DenoiseAlgorithm algorithm = DenoiseAlgorithm::Average;
        int kernelSize = 3;
        BorderMode borderMode = BorderMode::Clamp;
    };

    struct WatermarkOptions
    {
        std::string text = "WATERMARK";
        int fontPixelHeight = 64;
        float color[3] = { 1.0f, 1.0f, 1.0f };
        float opacity = 0.35f;
        float centerX = 0.5f;
        float centerY = 0.5f;
        float height = 0.15f;
        float rotationDegrees = -30.0f;
        bool tile = false;
        float tileSpacing = 0.25f;
    };

    int ScaleImage(const ImageBufferView& src,
                   ImageBufferView& dst,
                   const ScaleOptions& options);

    int RotateImage(const ImageBufferView& src,
                    ImageBufferView& dst,
                    const RotateOptions& options);

    int DenoiseImage(const ImageBufferView& src,
                     ImageBufferView& dst,
                     const DenoiseOptions& options);

    int WatermarkImage(const ImageBufferView& src,
                       ImageBufferView& dst,
                       const WatermarkOptions& options);
}

#endif // IMAGEPROCESS_H
