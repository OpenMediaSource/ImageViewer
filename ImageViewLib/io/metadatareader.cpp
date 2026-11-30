#include "metadatareader.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "imagedefines.h"
#include "imageformat.h"
#include "imagegif.h"
#include "imageheif.h"
#include "imageraw.h"
#include "imagewebp.h"
#include "imagemetadata.h"

namespace Image
{
namespace
{
    const std::size_t kMaxScanBytes = 64u * 1024u * 1024u;

    bool ReadFileBytes(const char* path, std::vector<uint8_t>& out)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file)
            return false;

        const std::streamoff size = file.tellg();
        if (size <= 0 || static_cast<std::uint64_t>(size) > kMaxScanBytes)
            return false;

        out.resize(static_cast<std::size_t>(size));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(out.data()),
                       static_cast<std::streamsize>(out.size())))
        {
            out.clear();
            return false;
        }
        return true;
    }

    uint16_t ReadBe16(const uint8_t* p)
    {
        return static_cast<uint16_t>((p[0] << 8) | p[1]);
    }

    uint32_t ReadBe32(const uint8_t* p)
    {
        return (static_cast<uint32_t>(p[0]) << 24) |
               (static_cast<uint32_t>(p[1]) << 16) |
               (static_cast<uint32_t>(p[2]) << 8) |
               static_cast<uint32_t>(p[3]);
    }

    // Locate the APP1 "Exif\0\0" segment in a JPEG stream and parse it.
    bool ScanJpeg(const std::vector<uint8_t>& bytes, ImageMetadata& out)
    {
        const std::size_t n = bytes.size();
        if (n < 4 || bytes[0] != 0xFF || bytes[1] != 0xD8)
            return false;

        std::size_t pos = 2;
        while (pos + 1 < n)
        {
            if (bytes[pos] != 0xFF)
            {
                ++pos;
                continue;
            }
            const uint8_t marker = bytes[pos + 1];
            if (marker == 0xFF)   // fill byte
            {
                ++pos;
                continue;
            }
            pos += 2;

            // Standalone markers carry no length field.
            if (marker == 0xD8 || marker == 0xD9 ||
                (marker >= 0xD0 && marker <= 0xD7))
                continue;
            if (marker == 0xDA)   // start of scan; EXIF must precede
                break;
            if (pos + 2 > n)
                break;

            const uint16_t segLen = ReadBe16(bytes.data() + pos);
            if (segLen < 2 || pos + segLen > n)
                break;

            if (marker == 0xE1 && segLen >= 8)
            {
                const uint8_t* payload = bytes.data() + pos + 2;
                const std::size_t payloadLen = static_cast<std::size_t>(segLen) - 2;
                if (payloadLen >= 6 && std::memcmp(payload, "Exif\0\0", 6) == 0)
                {
                    if (ParseExifTiff(payload, payloadLen, out))
                        return true;
                }
            }
            pos += segLen;
        }
        return false;
    }

    void ReadPngText(const uint8_t* data, std::size_t len,
                     const std::string& type, ImageMetadata& out)
    {
        // tEXt: keyword\0text
        // iTXt: keyword\0 flag method lang\0 translated\0 text
        std::size_t keyEnd = 0;
        while (keyEnd < len && data[keyEnd] != 0)
            ++keyEnd;
        if (keyEnd >= len)
            return;
        const std::string keyword(reinterpret_cast<const char*>(data), keyEnd);
        if (keyword != "Description" && keyword != "Comment")
            return;

        std::size_t textOff = keyEnd + 1;
        if (type == "iTXt")
        {
            if (textOff + 2 > len)
                return;
            const uint8_t compressionFlag = data[textOff];
            textOff += 2;   // flag + method
            // language tag
            while (textOff < len && data[textOff] != 0)
                ++textOff;
            ++textOff;
            // translated keyword
            while (textOff < len && data[textOff] != 0)
                ++textOff;
            ++textOff;
            if (compressionFlag != 0 || textOff > len)
                return;
        }

        if (textOff > len)
            return;
        const std::string text(reinterpret_cast<const char*>(data + textOff),
                               len - textOff);
        if (keyword == "Description")
            out.description = text;
        else
            out.comment = text;
    }

    // Locate an eXIf chunk (raw TIFF) or text descriptions in a PNG stream.
    bool ScanPng(const std::vector<uint8_t>& bytes, ImageMetadata& out)
    {
        static const uint8_t kSignature[8] =
            { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
        const std::size_t n = bytes.size();
        if (n < 8 || std::memcmp(bytes.data(), kSignature, 8) != 0)
            return false;

        bool foundExif = false;
        std::size_t pos = 8;
        while (pos + 8 <= n)
        {
            const uint32_t chunkLen = ReadBe32(bytes.data() + pos);
            const std::string type(
                reinterpret_cast<const char*>(bytes.data() + pos + 4), 4);
            const std::size_t dataOff = pos + 8;
            if (static_cast<std::uint64_t>(chunkLen) > n - dataOff)
                break;

            if (type == "eXIf")
            {
                if (ParseExifTiff(bytes.data() + dataOff,
                                  static_cast<std::size_t>(chunkLen), out))
                {
                    foundExif = true;
                }
            }
            else if (type == "tEXt" || type == "iTXt")
            {
                ReadPngText(bytes.data() + dataOff,
                            static_cast<std::size_t>(chunkLen), type, out);
            }
            else if (type == "IEND")
            {
                break;
            }

            const std::size_t advance =
                static_cast<std::size_t>(chunkLen) + 12;   // len+type+data+crc
            if (advance > n - pos)
                break;
            pos += advance;
        }
        return foundExif;
    }

    // A TIFF file starts directly with an IFD structure.
    bool ScanTiff(const std::vector<uint8_t>& bytes, ImageMetadata& out)
    {
        return ParseExifTiff(bytes.data(), bytes.size(), out);
    }
} // namespace

int ReadImageMetadata(const char* path, int format, ImageMetadata& out)
{
    if (!path)
        return IMAGE_ERROR_NULL_POINTER;

    switch (format)
    {
    case Format::IMAGE_FORMAT_RAW:
        return RawReadMetadata(path, out);
    case Format::IMAGE_FORMAT_HEIF:
    case Format::IMAGE_FORMAT_AVIF:
        return HeifReadMetadata(path, out);
    case Format::IMAGE_FORMAT_WEBP:
        return WebpReadMetadata(path, out);
    case Format::IMAGE_FORMAT_GIF:
        return GifReadMetadata(path, out);
    case Format::IMAGE_FORMAT_JPEG:
    case Format::IMAGE_FORMAT_PNG:
    case Format::IMAGE_FORMAT_TIFF:
    {
        std::vector<uint8_t> bytes;
        if (!ReadFileBytes(path, bytes))
            return IMAGE_ERROR_FILE_READ_FAILED;

        bool ok = false;
        if (format == Format::IMAGE_FORMAT_JPEG)
            ok = ScanJpeg(bytes, out);
        else if (format == Format::IMAGE_FORMAT_PNG)
            ok = ScanPng(bytes, out);
        else
            ok = ScanTiff(bytes, out);
        return ok ? IMAGE_ERROR_OK : IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }
    default:
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }
}

} // namespace Image
