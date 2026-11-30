#ifndef IMAGE_METADATA_READER_H
#define IMAGE_METADATA_READER_H

// ============================================================================
// Format-dispatching metadata reader.
//
// Container / codec layers are reused where available (LibRaw for RAW,
// libheif for HEIF/AVIF, webpdemux for WebP, giflib for GIF). JPEG/PNG/TIFF
// are scanned by this module and the raw EXIF block is handed to the pure
// TIFF parser in Image::ParseExifTiff().
//
// Safe to call from a background thread: it only reads the file and allocates
// CPU-side buffers.
// ============================================================================

#include "imagemetadata.h"

namespace Image
{
    // Read metadata for `path`. `format` is a Format::ImgFormat value (the
    // caller normally has it from Image::ImProbe). Fills `out` on success.
    // Returns IMAGE_ERROR_OK when any metadata was parsed, otherwise a
    // negative IMAGE_ERROR_* code. Basic file info is not part of `out`.
    int ReadImageMetadata(const char* path, int format, ImageMetadata& out);
}

#endif // IMAGE_METADATA_READER_H
