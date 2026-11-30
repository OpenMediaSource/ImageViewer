#include "imagemetadata.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// ============================================================================
// Self-contained TIFF/EXIF parser.
//
// Supports the common 8/16/32-bit integer, rational and ASCII types used by
// camera EXIF. All offsets and counts are bounds-checked against the supplied
// buffer, and IFD traversal is limited to IFD0 -> ExifIFD -> GPSIFD.
// ============================================================================

namespace Image
{
namespace
{
    const std::size_t kMaxMetadataBytes = 64u * 1024u * 1024u;
    const std::size_t kMaxAsciiLength = 1024;
    const std::size_t kMaxEntries = 4096;

    // TIFF field types.
    enum : uint16_t
    {
        kTypeByte = 1,
        kTypeAscii = 2,
        kTypeShort = 3,
        kTypeLong = 4,
        kTypeRational = 5,
        kTypeSByte = 6,
        kTypeUndefined = 7,
        kTypeSShort = 8,
        kTypeSLong = 9,
        kTypeSRational = 10,
        kTypeFloat = 11,
        kTypeDouble = 12
    };

    std::size_t TypeSize(uint16_t type)
    {
        switch (type)
        {
        case kTypeByte:
        case kTypeAscii:
        case kTypeSByte:
        case kTypeUndefined:
            return 1;
        case kTypeShort:
        case kTypeSShort:
            return 2;
        case kTypeLong:
        case kTypeSLong:
        case kTypeFloat:
            return 4;
        case kTypeRational:
        case kTypeSRational:
        case kTypeDouble:
            return 8;
        default:
            return 0;
        }
    }

    class TiffReader
    {
    public:
        TiffReader(const uint8_t* data, std::size_t size, bool littleEndian)
            : data_(data), size_(size), little_(littleEndian) {}

        std::size_t Size() const { return size_; }

        bool U8(std::size_t off, uint8_t& value) const
        {
            if (off >= size_) return false;
            value = data_[off];
            return true;
        }

        bool U16(std::size_t off, uint16_t& value) const
        {
            if (off + 2 > size_) return false;
            if (little_)
                value = static_cast<uint16_t>(data_[off] | (data_[off + 1] << 8));
            else
                value = static_cast<uint16_t>((data_[off] << 8) | data_[off + 1]);
            return true;
        }

        bool U32(std::size_t off, uint32_t& value) const
        {
            if (off + 4 > size_) return false;
            if (little_)
            {
                value = static_cast<uint32_t>(data_[off]) |
                        (static_cast<uint32_t>(data_[off + 1]) << 8) |
                        (static_cast<uint32_t>(data_[off + 2]) << 16) |
                        (static_cast<uint32_t>(data_[off + 3]) << 24);
            }
            else
            {
                value = (static_cast<uint32_t>(data_[off]) << 24) |
                        (static_cast<uint32_t>(data_[off + 1]) << 16) |
                        (static_cast<uint32_t>(data_[off + 2]) << 8) |
                        static_cast<uint32_t>(data_[off + 3]);
            }
            return true;
        }

        bool I32(std::size_t off, int32_t& value) const
        {
            uint32_t raw = 0;
            if (!U32(off, raw)) return false;
            value = static_cast<int32_t>(raw);
            return true;
        }

        bool Bytes(std::size_t off, std::size_t n, std::string& out) const
        {
            if (off > size_ || n > size_ - off) return false;
            out.assign(reinterpret_cast<const char*>(data_ + off), n);
            return true;
        }

    private:
        const uint8_t* data_;
        std::size_t size_;
        bool little_;
    };

    struct TiffEntry
    {
        uint16_t tag = 0;
        uint16_t type = 0;
        uint32_t count = 0;
        std::size_t fieldOff = 0;   // offset of the 8-byte IFD entry payload
    };

    // Resolve the absolute location of an entry's value data.
    bool EntryLayout(const TiffReader& r, const TiffEntry& e,
                     std::size_t& elemSize, std::size_t& dataOff,
                     std::size_t& byteLen)
    {
        elemSize = TypeSize(e.type);
        if (elemSize == 0) return false;
        if (e.count == 0) return false;
        if (static_cast<std::size_t>(e.count) > kMaxMetadataBytes / elemSize)
            return false;
        byteLen = elemSize * static_cast<std::size_t>(e.count);

        if (byteLen <= 4)
        {
            dataOff = e.fieldOff;   // value stored inline
        }
        else
        {
            uint32_t off = 0;
            if (!r.U32(e.fieldOff, off)) return false;
            dataOff = static_cast<std::size_t>(off);
        }
        if (dataOff > r.Size() || byteLen > r.Size() - dataOff) return false;
        return true;
    }

    bool ReadUInt(const TiffReader& r, const TiffEntry& e, uint32_t index,
                  uint32_t& value)
    {
        std::size_t elemSize = 0, dataOff = 0, byteLen = 0;
        if (!EntryLayout(r, e, elemSize, dataOff, byteLen)) return false;
        if (index >= e.count) return false;
        const std::size_t off = dataOff + static_cast<std::size_t>(index) * elemSize;

        switch (e.type)
        {
        case kTypeByte:
        case kTypeUndefined:
        {
            uint8_t v = 0;
            if (!r.U8(off, v)) return false;
            value = v;
            return true;
        }
        case kTypeSByte:
        {
            uint8_t v = 0;
            if (!r.U8(off, v)) return false;
            value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(v)));
            return true;
        }
        case kTypeShort:
        {
            uint16_t v = 0;
            if (!r.U16(off, v)) return false;
            value = v;
            return true;
        }
        case kTypeSShort:
        {
            uint16_t v = 0;
            if (!r.U16(off, v)) return false;
            value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(v)));
            return true;
        }
        case kTypeLong:
            return r.U32(off, value);
        case kTypeSLong:
        {
            int32_t s = 0;
            if (!r.I32(off, s)) return false;
            value = static_cast<uint32_t>(s);
            return true;
        }
        default:
            return false;
        }
    }

    bool ReadRational(const TiffReader& r, const TiffEntry& e, uint32_t index,
                      double& value)
    {
        std::size_t elemSize = 0, dataOff = 0, byteLen = 0;
        if (!EntryLayout(r, e, elemSize, dataOff, byteLen)) return false;
        if (index >= e.count) return false;
        const std::size_t off = dataOff + static_cast<std::size_t>(index) * elemSize;

        uint32_t num = 0, den = 0;
        if (!r.U32(off, num)) return false;
        if (!r.U32(off + 4, den)) return false;
        if (den == 0) return false;
        if (e.type == kTypeSRational)
            value = static_cast<double>(static_cast<int32_t>(num)) /
                    static_cast<double>(static_cast<int32_t>(den));
        else
            value = static_cast<double>(num) / static_cast<double>(den);
        return true;
    }

    std::string ReadAscii(const TiffReader& r, const TiffEntry& e)
    {
        std::size_t elemSize = 0, dataOff = 0, byteLen = 0;
        if (!EntryLayout(r, e, elemSize, dataOff, byteLen)) return std::string();
        if (elemSize != 1) return std::string();

        std::size_t n = byteLen;
        if (n > kMaxAsciiLength) n = kMaxAsciiLength;
        std::string s;
        if (!r.Bytes(dataOff, n, s)) return std::string();
        return s;
    }

    bool ParseIfd(const TiffReader& r, uint32_t ifdOff, uint32_t& nextIfd,
                  std::vector<TiffEntry>& entries)
    {
        entries.clear();
        nextIfd = 0;

        const std::size_t base = static_cast<std::size_t>(ifdOff);
        if (base > r.Size()) return false;

        uint16_t count = 0;
        if (!r.U16(base, count)) return false;
        if (count > kMaxEntries) return false;

        const std::size_t entriesOff = base + 2;
        if (entriesOff > r.Size()) return false;
        // Each entry is 12 bytes, followed by a 4-byte next-IFD pointer.
        if (static_cast<std::size_t>(count) > (r.Size() - entriesOff) / 12)
            return false;

        entries.reserve(count);
        for (uint16_t i = 0; i < count; ++i)
        {
            const std::size_t off = entriesOff + static_cast<std::size_t>(i) * 12;
            TiffEntry e;
            if (!r.U16(off, e.tag)) return false;
            if (!r.U16(off + 2, e.type)) return false;
            if (!r.U32(off + 4, e.count)) return false;
            e.fieldOff = off + 8;
            entries.push_back(e);
        }

        const std::size_t nextOff =
            entriesOff + static_cast<std::size_t>(count) * 12;
        if (!r.U32(nextOff, nextIfd)) nextIfd = 0;
        return true;
    }

    std::string TrimAscii(const std::string& s)
    {
        std::size_t end = s.size();
        while (end > 0 && (s[end - 1] == '\0' || s[end - 1] == ' '))
            --end;
        std::size_t begin = 0;
        while (begin < end && (s[begin] == ' ' || s[begin] == '\t'))
            ++begin;
        return s.substr(begin, end - begin);
    }

    std::string FormatDouble(double v)
    {
        if (!std::isfinite(v)) return std::string();
        char buf[64];
        // %.6g keeps typical EXIF values compact without trailing zeros.
        std::snprintf(buf, sizeof(buf), "%.6g", v);
        return std::string(buf);
    }
} // namespace

bool ParseExifTiff(const uint8_t* data, std::size_t size, ImageMetadata& out)
{
    if (!data || size < 8 || size > kMaxMetadataBytes)
        return false;

    // Skip an "Exif\0\0" prefix (JPEG APP1 / some WebP encoders).
    if (size >= 6 && std::memcmp(data, "Exif\0\0", 6) == 0)
    {
        data += 6;
        size -= 6;
    }
    if (size < 8) return false;

    bool little = false;
    if (data[0] == 'I' && data[1] == 'I' && data[2] == 0x2A && data[3] == 0x00)
        little = true;
    else if (data[0] == 'M' && data[1] == 'M' && data[2] == 0x00 && data[3] == 0x2A)
        little = false;
    else
        return false;

    TiffReader r(data, size, little);

    uint32_t ifd0Off = 0;
    if (!r.U32(4, ifd0Off)) return false;

    std::vector<TiffEntry> entries;
    uint32_t nextIfd = 0;
    if (!ParseIfd(r, ifd0Off, nextIfd, entries)) return false;

    uint32_t exifIfdOff = 0;
    uint32_t gpsIfdOff = 0;

    for (const TiffEntry& e : entries)
    {
        switch (e.tag)
        {
        case 0x010F: out.make = TrimAscii(ReadAscii(r, e)); break;
        case 0x0110: out.model = TrimAscii(ReadAscii(r, e)); break;
        case 0x0131: out.software = TrimAscii(ReadAscii(r, e)); break;
        case 0x0132:
            if (out.dateTimeOriginal.empty())
                out.dateTimeOriginal = TrimAscii(ReadAscii(r, e));
            break;
        case 0x013B: out.artist = TrimAscii(ReadAscii(r, e)); break;
        case 0x010E: out.description = TrimAscii(ReadAscii(r, e)); break;
        case 0x0112:
        {
            uint32_t v = 0;
            if (ReadUInt(r, e, 0, v)) out.orientation = static_cast<int>(v);
            break;
        }
        case 0x8769: ReadUInt(r, e, 0, exifIfdOff); break;
        case 0x8825: ReadUInt(r, e, 0, gpsIfdOff); break;
        default: break;
        }
    }

    out.hasExif = true;

    if (exifIfdOff != 0 && ParseIfd(r, exifIfdOff, nextIfd, entries))
    {
        for (const TiffEntry& e : entries)
        {
            switch (e.tag)
            {
            case 0x829A: // ExposureTime
            {
                double v = 0.0;
                if (ReadRational(r, e, 0, v) && v > 0.0)
                {
                    if (v < 1.0)
                    {
                        const long denom = std::lround(1.0 / v);
                        if (denom > 0)
                            out.exposureTime = "1/" + std::to_string(denom);
                        else
                            out.exposureTime = FormatDouble(v);
                    }
                    else
                    {
                        out.exposureTime = FormatDouble(v);
                    }
                }
                break;
            }
            case 0x829D: ReadRational(r, e, 0, out.fNumber); break;
            case 0x8827:
            {
                uint32_t v = 0;
                if (ReadUInt(r, e, 0, v)) out.isoSpeed = static_cast<int>(v);
                break;
            }
            case 0x9003: out.dateTimeOriginal = TrimAscii(ReadAscii(r, e)); break;
            case 0x920A: ReadRational(r, e, 0, out.focalLength); break;
            case 0xA405:
            {
                uint32_t v = 0;
                if (ReadUInt(r, e, 0, v))
                    out.focalLength35 = static_cast<double>(v);
                break;
            }
            case 0xA001:
            {
                uint32_t v = 0;
                if (ReadUInt(r, e, 0, v))
                {
                    if (v == 1) out.colorSpace = "sRGB";
                    else if (v == 2) out.colorSpace = "Adobe RGB";
                    else if (v == 0xFFFF) out.colorSpace = "Uncalibrated";
                }
                break;
            }
            case 0xA433: out.lensMake = TrimAscii(ReadAscii(r, e)); break;
            case 0xA434: out.lens = TrimAscii(ReadAscii(r, e)); break;
            default: break;
            }
        }
    }

    if (gpsIfdOff != 0 && ParseIfd(r, gpsIfdOff, nextIfd, entries))
    {
        double lat[3] = { 0.0, 0.0, 0.0 };
        double lon[3] = { 0.0, 0.0, 0.0 };
        GpsInfo gps;
        bool haveLat = false, haveLon = false;

        for (const TiffEntry& e : entries)
        {
            switch (e.tag)
            {
            case 1:
                haveLat = ReadRational(r, e, 0, lat[0]) &&
                          ReadRational(r, e, 1, lat[1]) &&
                          ReadRational(r, e, 2, lat[2]);
                break;
            case 2:
            {
                const std::string ref = TrimAscii(ReadAscii(r, e));
                if (!ref.empty()) gps.latRef = ref[0];
                break;
            }
            case 3:
                haveLon = ReadRational(r, e, 0, lon[0]) &&
                          ReadRational(r, e, 1, lon[1]) &&
                          ReadRational(r, e, 2, lon[2]);
                break;
            case 4:
            {
                const std::string ref = TrimAscii(ReadAscii(r, e));
                if (!ref.empty()) gps.lonRef = ref[0];
                break;
            }
            case 5:
            {
                double alt = 0.0;
                if (ReadRational(r, e, 0, alt))
                {
                    gps.hasAltitude = true;
                    gps.altitude = alt;
                }
                break;
            }
            case 6:
            {
                uint32_t ref = 0;
                if (ReadUInt(r, e, 0, ref) && ref == 1)
                    gps.altitude = -gps.altitude;
                break;
            }
            default: break;
            }
        }

        if (haveLat)
        {
            gps.valid = true;
            gps.latitude = lat[0] + lat[1] / 60.0 + lat[2] / 3600.0;
            if (gps.latRef == 'S') gps.latitude = -gps.latitude;
        }
        if (haveLon)
        {
            gps.valid = true;
            gps.longitude = lon[0] + lon[1] / 60.0 + lon[2] / 3600.0;
            if (gps.lonRef == 'W') gps.longitude = -gps.longitude;
        }
        if (gps.valid)
            out.gps = gps;
    }

    return true;
}

bool ParseExifOffsetBlock(const uint8_t* data, std::size_t size,
                          ImageMetadata& out)
{
    if (!data || size < 8) return false;

    const uint32_t offset = (static_cast<uint32_t>(data[0]) << 24) |
                            (static_cast<uint32_t>(data[1]) << 16) |
                            (static_cast<uint32_t>(data[2]) << 8) |
                            static_cast<uint32_t>(data[3]);

    // Interpretation 1: offset measured after the 4-byte field (libheif).
    const std::size_t posA = 4 + static_cast<std::size_t>(offset);
    if (posA + 8 <= size && ParseExifTiff(data + posA, size - posA, out))
        return true;

    // Interpretation 2: offset measured from the payload start.
    const std::size_t posB = static_cast<std::size_t>(offset);
    if (posB + 8 <= size && ParseExifTiff(data + posB, size - posB, out))
        return true;

    return false;
}

} // namespace Image
