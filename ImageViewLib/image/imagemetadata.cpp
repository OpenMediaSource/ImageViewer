#include "imagemetadata.h"

#include <vector>

#include "imagedefines.h"
#include "imageformat.h"
#include "imagegif.h"
#include "imageheif.h"
#include "imagemetareader.h"
#include "imageraw.h"
#include "imagewebp.h"

// ============================================================================
// Metadata dispatcher.
//
// The data model (Image::ImageMetadata) and this entry point live with the
// core image API; the TIFF/EXIF parser and the JPEG/PNG/TIFF container scanners
// live in the io layer (io/imagemetareader.*). Per-codec extraction is reused
// from LibRaw / libheif / webpdemux / giflib.
// ============================================================================

namespace Image
{
int ImReadMetaData(std::string path, int format, ImageMetadata& out)
{
    if (path.empty())
        return IMAGE_ERROR_NULL_POINTER;

    switch (format)
    {
    case Format::IMAGE_FORMAT_RAW:
        return RawReadMetadata(path.c_str(), out);
    case Format::IMAGE_FORMAT_HEIF:
    case Format::IMAGE_FORMAT_AVIF:
        return HeifReadMetadata(path.c_str(), out);
    case Format::IMAGE_FORMAT_WEBP:
        return WebpReadMetadata(path.c_str(), out);
    case Format::IMAGE_FORMAT_GIF:
        return GifReadMetadata(path.c_str(), out);
    case Format::IMAGE_FORMAT_JPEG:
    case Format::IMAGE_FORMAT_PNG:
    case Format::IMAGE_FORMAT_TIFF:
        return ImageIO::ReadExifContainer(path, format, out);
    default:
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }
}
} // namespace Image
