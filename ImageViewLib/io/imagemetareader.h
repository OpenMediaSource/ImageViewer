#ifndef IMAGE_METADATA_READER_H
#define IMAGE_METADATA_READER_H

// ============================================================================
// Image metadata parsing (io layer).
//
// The pure TIFF/EXIF parser and the JPEG/PNG/TIFF container scanners live here
// because they sit next to the codec wrappers. The public data model and the
// format dispatcher (Image::ImReadMetaData) live in image/imagemetadata.h.
//
// Codecs that receive an EXIF block (libheif HEIF/AVIF, libwebp WebP) forward
// it to ParseExifTiff()/ParseExifOffsetBlock().
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <string>

#include "imagemetadata.h"   // Image::ImageMetadata / Image::GpsInfo

namespace ImageIO
{
    // Parse a TIFF/EXIF byte block (IFD0 + Exif + GPS sub-IFDs) into out.
    // `data` may point either at the TIFF header ("II*\0"/"MM\0*") or at an
    // "Exif\0\0" prefixed block; the prefix is skipped automatically.
    // Fields already set in `out` are preserved on failure (partial success).
    // Returns true if a valid TIFF header + IFD0 was found.
    bool ParseExifTiff(const uint8_t* data, std::size_t size,
                       Image::ImageMetadata& out);

    // Parse the ISO BMFF (HEIF/AVIF) EXIF item payload: a 4-byte big-endian
    // offset followed by the TIFF block. Both the "offset from payload start"
    // and "offset after the 4-byte field" interpretations are tried.
    bool ParseExifOffsetBlock(const uint8_t* data, std::size_t size,
                              Image::ImageMetadata& out);

    // Read the EXIF block directly from a JPEG (APP1), PNG (eXIf/text) or TIFF
    // container. No pixel decoding is performed. `format` is a Format::ImgFormat
    // value. Returns IMAGE_ERROR_OK when a TIFF/EXIF block was parsed, otherwise
    // a negative IMAGE_ERROR_* code.
    int ReadExifContainer(const std::string& path, int format,
                          Image::ImageMetadata& out);
}

#endif // IMAGE_METADATA_READER_H
