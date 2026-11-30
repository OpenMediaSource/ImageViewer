#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include "log.h"
#include "imagedefines.h"
#include "imageraw.h"

// ============================================================================
// Camera RAW I/O via LibRaw.
//
// Build: cmake -DWITH_LIBRAW=ON  (auto-detects system LibRaw or submodule)
// ============================================================================

#ifdef HAS_LIBRAW
#include "libraw/libraw.h"

int RawRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
    if (!filename) {
        LOGE("RawRead: null filename");
        return IMAGE_ERROR_NULL_POINTER;
    }

    LibRaw rawProcessor;
    int ret = rawProcessor.open_file(filename);
    if (ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: cannot open %s -- %s", filename, libraw_strerror(ret));
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    ret = rawProcessor.unpack();
    if (ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: unpack failed for %s -- %s", filename, libraw_strerror(ret));
        rawProcessor.recycle();
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    rawProcessor.imgdata.params.output_bps = 8;
    ret = rawProcessor.dcraw_process();
    if (ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: dcraw_process failed for %s -- %s", filename, libraw_strerror(ret));
        rawProcessor.recycle();
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    // LibRaw owns the processed RGB bitmap.  Hand it to ImageBuffer directly
    // instead of allocating a second buffer and memcpy'ing the pixels.
    libraw_processed_image_t* procImg = rawProcessor.dcraw_make_mem_image(&ret);
    if (!procImg || ret != LIBRAW_SUCCESS) {
        LOGE("RawRead: dcraw_make_mem_image failed for %s", filename);
        rawProcessor.recycle();
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    if (procImg->type != LIBRAW_IMAGE_BITMAP || procImg->colors != 3) {
        LOGE("RawRead: unexpected output type=%d colors=%d", procImg->type, procImg->colors);
        LibRaw::dcraw_clear_mem(procImg);
        rawProcessor.recycle();
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    if (procImg->bits != 8) {
        LOGE("RawRead: unexpected output bits=%d (expected 8)", procImg->bits);
        LibRaw::dcraw_clear_mem(procImg);
        rawProcessor.recycle();
        return IMAGE_ERROR_CONVERSION_FAILED;
    }

    // Use the processed bitmap's own dimensions, not imgdata.sizes.  LibRaw
    // swaps width/height in dcraw_make_mem_image() for 90/270-degree
    // orientations (S.flip & 4), so sizes.width/height stay pre-rotation and
    // would declare a transposed buffer for portrait RAW files.
    const int width  = static_cast<int>(procImg->width);
    const int height = static_cast<int>(procImg->height);
    if (width <= 0 || height <= 0) {
        LOGE("RawRead: invalid dimensions %dx%d", width, height);
        LibRaw::dcraw_clear_mem(procImg);
        rawProcessor.recycle();
        return IMAGE_ERROR_INVALID_SIZE;
    }

    std::shared_ptr<void> owner(procImg, [](void* p) {
        LibRaw::dcraw_clear_mem(static_cast<libraw_processed_image_t*>(p));
    });
    Image::ImageBuffer buf = Image::ImageBuffer::Wrap(
        procImg->data, static_cast<size_t>(procImg->data_size),
        width, height, procImg->colors, 0, std::move(owner));

    rawProcessor.recycle();

    if (!buf.Valid())
        return IMAGE_ERROR_INVALID_SIZE;

    out = std::move(buf);
    return IMAGE_ERROR_OK;
}

namespace
{
    std::string JsonSafeString(const char* s)
    {
        return s ? std::string(s) : std::string();
    }

    std::string FormatExposureSeconds(float seconds)
    {
        if (!(seconds > 0.0f)) return std::string();
        if (seconds < 1.0f)
        {
            const long denom = std::lround(1.0 / static_cast<double>(seconds));
            if (denom > 0)
                return "1/" + std::to_string(denom);
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.6g", static_cast<double>(seconds));
        return std::string(buf);
    }

    std::string FormatTimestamp(std::time_t ts)
    {
        if (ts <= 0) return std::string();
        std::tm tmv = {};
#ifdef _WIN32
        localtime_s(&tmv, &ts);
#else
        localtime_r(&ts, &tmv);
#endif
        char buf[32] = {};
        if (std::strftime(buf, sizeof(buf), "%Y:%m:%d %H:%M:%S", &tmv) == 0)
            return std::string();
        return std::string(buf);
    }

    std::string ColorSpaceName(int exifColorSpace)
    {
        if (exifColorSpace == 1) return "sRGB";
        if (exifColorSpace == 2) return "Adobe RGB";
        if (exifColorSpace == 0xFFFF) return "Uncalibrated";
        return std::string();
    }
} // namespace

int RawReadMetadata(const char* filename, Image::ImageMetadata& out)
{
    if (!filename) return IMAGE_ERROR_NULL_POINTER;

    LibRaw rawProcessor;
    int ret = rawProcessor.open_file(filename);
    if (ret != LIBRAW_SUCCESS)
    {
        LOGE("RawReadMetadata: cannot open %s -- %s", filename,
             libraw_strerror(ret));
        return IMAGE_ERROR_FILE_OPEN_FAILED;
    }

    const libraw_iparams_t& idata = rawProcessor.imgdata.idata;
    const libraw_imgother_t& other = rawProcessor.imgdata.other;
    const libraw_lensinfo_t& lens = rawProcessor.imgdata.lens;

    out.make = idata.make[0] ? JsonSafeString(idata.make)
                             : JsonSafeString(idata.normalized_make);
    out.model = idata.model[0] ? JsonSafeString(idata.model)
                               : JsonSafeString(idata.normalized_model);
    out.software = JsonSafeString(idata.software);
    out.artist = JsonSafeString(other.artist);
    out.description = JsonSafeString(other.desc);

    out.lens = lens.Lens[0] ? JsonSafeString(lens.Lens)
                            : JsonSafeString(lens.makernotes.Lens);
    out.lensMake = JsonSafeString(lens.LensMake);

    if (other.iso_speed > 0.0f)
        out.isoSpeed = static_cast<int>(std::lround(static_cast<double>(other.iso_speed)));
    if (other.aperture > 0.0f)
        out.fNumber = static_cast<double>(other.aperture);
    if (other.focal_len > 0.0f)
        out.focalLength = static_cast<double>(other.focal_len);
    out.exposureTime = FormatExposureSeconds(other.shutter);
    out.dateTimeOriginal = FormatTimestamp(other.timestamp);

    if (lens.FocalLengthIn35mmFormat > 0)
        out.focalLength35 = static_cast<double>(lens.FocalLengthIn35mmFormat);

    out.colorSpace = ColorSpaceName(rawProcessor.imgdata.color.ExifColorSpace);

    const libraw_gps_info_t& gps = other.parsed_gps;
    const bool hasLat = gps.latitude[0] != 0.0f || gps.latitude[1] != 0.0f ||
                        gps.latitude[2] != 0.0f;
    const bool hasLon = gps.longitude[0] != 0.0f || gps.longitude[1] != 0.0f ||
                        gps.longitude[2] != 0.0f;
    if (hasLat || hasLon)
    {
        out.gps.valid = true;
        out.gps.latRef = gps.latref;
        out.gps.lonRef = gps.longref;
        out.gps.latitude = static_cast<double>(gps.latitude[0]) +
                           static_cast<double>(gps.latitude[1]) / 60.0 +
                           static_cast<double>(gps.latitude[2]) / 3600.0;
        out.gps.longitude = static_cast<double>(gps.longitude[0]) +
                            static_cast<double>(gps.longitude[1]) / 60.0 +
                            static_cast<double>(gps.longitude[2]) / 3600.0;
        if (gps.latref == 'S') out.gps.latitude = -out.gps.latitude;
        if (gps.longref == 'W') out.gps.longitude = -out.gps.longitude;
        out.gps.hasAltitude = gps.altitude != 0.0f;
        out.gps.altitude = static_cast<double>(gps.altitude);
        if (gps.altref == 1) out.gps.altitude = -out.gps.altitude;
    }

    out.hasExif = true;
    rawProcessor.recycle();
    return IMAGE_ERROR_OK;
}

#else  // !HAS_LIBRAW -- stubs

int RawRead(const char*, Image::ImageBuffer&)
{
    LOGE("RawRead: LibRaw not available (rebuild with WITH_LIBRAW=ON)");
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

int RawReadMetadata(const char*, Image::ImageMetadata&)
{
    return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
}

#endif  // HAS_LIBRAW
