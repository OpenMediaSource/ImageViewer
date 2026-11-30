#ifndef IMAGE_METADATA_H
#define IMAGE_METADATA_H

// ============================================================================
// Image metadata: a small, format-independent view of EXIF / container data.
//
// This header holds the data model and the ImReadMetaData dispatcher declared
// with the core image API. The TIFF/EXIF parser and JPEG/PNG/TIFF container
// scanners live in the io layer (io/imagemetareader.*); per-codec extraction is
// reused from LibRaw / libheif / webpdemux / giflib.
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <string>

namespace Image
{
    // GPS coordinates decoded from the EXIF GPS IFD.
    struct GpsInfo
    {
        bool valid = false;
        char latRef = '\0';        // 'N' / 'S'
        char lonRef = '\0';        // 'E' / 'W'
        double latitude = 0.0;     // decimal degrees, signed by latRef
        double longitude = 0.0;    // decimal degrees, signed by lonRef
        bool hasAltitude = false;
        double altitude = 0.0;     // metres
    };

    // Common EXIF / container metadata. Basic file info (name, path, size,
    // dimensions) is derived by the UI from the load context, not stored here.
    struct ImageMetadata
    {
        bool hasExif = false;
        std::string make;
        std::string model;
        std::string lens;
        std::string lensMake;
        std::string software;
        std::string artist;
        std::string description;        // ImageDescription / PNG text
        std::string dateTimeOriginal;   // "YYYY:MM:DD HH:MM:SS"
        std::string exposureTime;       // "1/250" or "2"
        double fNumber = 0.0;
        int isoSpeed = 0;
        double focalLength = 0.0;       // mm
        double focalLength35 = 0.0;     // mm, 35mm equivalent
        int orientation = 0;            // EXIF orientation 1..8, 0 = unknown
        std::string colorSpace;         // "sRGB" / "Adobe RGB" / ...
        std::string comment;            // GIF comment / PNG Comment
        GpsInfo gps;
    };
    // Read metadata for `path` without decoding pixels. `format` is a
    // Format::ImgFormat value (normally from ImProbe). Dispatches to the
    // matching codec / container scanner and fills `out` on success.
    // Returns IMAGE_ERROR_OK when any metadata was parsed, otherwise a
    // negative IMAGE_ERROR_* code. Basic file info is not part of `out`.
    int ImReadMetaData(std::string path, int format, ImageMetadata& out);
}

#endif // IMAGE_METADATA_H
