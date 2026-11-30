#ifndef IMAGE_METADATA_H
#define IMAGE_METADATA_H

// ============================================================================
// Image metadata: a small, format-independent view of EXIF / container data.
//
// The pure TIFF/EXIF parser here has no third-party dependency. Container
// specific extraction (JPEG/PNG/TIFF/WebP/HEIF/RAW/GIF) lives in the io layer,
// which forwards the raw EXIF block to ParseExifTiff().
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

    // Parse a TIFF/EXIF byte block (IFD0 + Exif + GPS sub-IFDs) into out.
    // `data` may point either at the TIFF header ("II*\0"/"MM\0*") or at an
    // "Exif\0\0" prefixed block; the prefix is skipped automatically.
    // Fields already set in `out` are preserved on failure (partial success).
    // Returns true if a valid TIFF header + IFD0 was found.
    bool ParseExifTiff(const uint8_t* data, std::size_t size, ImageMetadata& out);

    // Parse the ISO BMFF (HEIF/AVIF) EXIF item payload: a 4-byte big-endian
    // offset followed by the TIFF block. Both the "offset from payload start"
    // and "offset after the 4-byte field" interpretations are tried.
    bool ParseExifOffsetBlock(const uint8_t* data, std::size_t size,
                              ImageMetadata& out);
}

#endif // IMAGE_METADATA_H
