#include "imagehdr.h"

#include <utility>

#include "imagehdrtonemap.h"
#include "log.h"
#include "stb_image.h"

int HdrRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
    if (!filename)
    {
        LOGE("HdrRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    int width = 0;
    int height = 0;
    int channels = 0;
    // Radiance files carry RGBE, so ask stb for three channels.
    float* pixels = stbi_loadf(filename, &width, &height, &channels, 3);
    if (!pixels)
    {
        LOGE("HdrRead: cannot decode %s: %s", filename, stbi_failure_reason());
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    if (width <= 0 || height <= 0)
    {
        stbi_image_free(pixels);
        return IMAGE_ERROR_INVALID_SIZE;
    }

    Image::ImageBuffer buf = Image::ImageBuffer::Alloc(width, height, 3);
    if (!buf.Valid())
    {
        stbi_image_free(pixels);
        return IMAGE_ERROR_OUT_OF_MEMORY;
    }

    const ImageHdr::ToneMapOptions options = ImageHdr::ResolveToneMapOptions();
    const int result = ImageHdr::ToneMapRadianceToSdr(
        pixels, width, height, 3, options, buf.data, 3);

    stbi_image_free(pixels);

    if (result != IMAGE_ERROR_OK)
    {
        LOGE("HdrRead: tone mapping failed for %s (code %d)", filename, result);
        return result;
    }

    LOGI("load HDR image: %s with %d x %d", filename, width, height);
    out = std::move(buf);
    return IMAGE_ERROR_OK;
}
