#ifndef IMAGEPROCESS_H
#define IMAGEPROCESS_H

namespace NsProcess
{
    struct ConstImageBufferView
    {
        const unsigned char* data = nullptr;
        int width = 0;
        int height = 0;
        int format = 0;
    };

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

    int ScaleImage(const ConstImageBufferView& src,
                   ImageBufferView& dst,
                   const ScaleOptions& options);

    int RotateImage(const ConstImageBufferView& src,
                    ImageBufferView& dst,
                    const RotateOptions& options);

    int DenoiseImage(const ConstImageBufferView& src,
                     ImageBufferView& dst,
                     const DenoiseOptions& options);
}

#endif // IMAGEPROCESS_H
