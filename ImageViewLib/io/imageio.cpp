#include <cstring>
#include <vector>
#include "imageio.h"
#include "imageutils.h"
#include "imageinfo.h"
#include "imageppm.h"
#include "imagetiff.h"
#include "imagegif.h"
#include "imagexpm.h"
#include "imagewebp.h"
#include "imageheif.h"
#include "imagehdr.h"
#include "imageraw.h"
#include "imageqoi.h"
#include "imageico.h"
#include "imageicns.h"
#include "imagedds.h"
#include "imagektx.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
// nanosvg implementations live in imagesvg.cpp.
#include "imagesvg.h"
#include "log.h"
#include "imagedefines.h"

namespace ImageIO
{
    bool ImageReader::Load(const std::string& filename)
    {
        fileName_ = filename;
        auto info = imageinfo::Parse<imageinfo::FilePathReader>(filename,
            imageinfo::GuessFormatFromFileExtension(filename));
        format_ = info.GetFormat();
        if (format_ != imageinfo::kFormatUnknown) {
            width_  = info.GetSize().width;
            height_ = info.GetSize().height;
        }
        fileSize_ = ImageUtils::GetFileSize(filename);
        desc_ = ImageUtils::GetFileExtension(filename);

        // Probe the luma depth for HEIF/AVIF so callers can pick the
        // high-bit-depth path without a second header parse.
        bitsPerChannel_ = 8;
        if (format_ == imageinfo::kFormatHeic || format_ == imageinfo::kFormatAvif)
        {
            int bits = static_cast<int>(info.GetBitDepth());
            if (bits <= 0)
                bits = HeifProbeBitDepth(filename.c_str());
            if (bits > 8)
                bitsPerChannel_ = bits;
        }
        return (format_ != imageinfo::kFormatUnknown);
    }

    int ImageReader::ReadFrame16(int index, Image::ImageBuffer& out,
                                 Image::ImageColorInfo* color,
                                 int preferredChannels)
    {
        out.Reset();
        if (color)
            *color = Image::ImageColorInfo{};
        if (index < 0)
            return IMAGE_ERROR_INVALID_SIZE;
        if (index != 0)
        {
            // libheif exposes only the primary image; multi-frame HBD is not
            // supported through this facade.
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }

        const bool isHeif = desc_ == "heif" || desc_ == "heic" ||
            desc_ == "hif" || format_ == imageinfo::kFormatHeic;
        const bool isAvif = desc_ == "avif" || format_ == imageinfo::kFormatAvif;
        if (!isHeif && !isAvif)
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;

        const int result = HeifRead16(fileName_.c_str(), out, color,
                                      preferredChannels);
        if (result == IMAGE_ERROR_OK)
        {
            width_ = out.width;
            height_ = out.height;
            channels_ = out.channels;
            bitsPerChannel_ = out.bitDepth;
        }
        return result;
    }

    int ImageReader::ReadFrame16(Image::ImageBuffer& out,
                                 Image::ImageColorInfo* color,
                                 int preferredChannels)
    {
        return ReadFrame16(0, out, color, preferredChannels);
    }

    // Convenience: reads the first frame — delegates to ReadFrame(0).
    int ImageReader::ReadFrame(unsigned char*& buffer)
    {
        return ReadFrame(0, buffer);
    }

    int ImageReader::ReadFrame(int index, unsigned char*& buffer)
    {
        const int result = ReadFrame(index, lastFrame_);
        buffer = (result == IMAGE_ERROR_OK) ? lastFrame_.data : nullptr;
        return result;
    }

    int ImageReader::ReadFrame(int index, Image::ImageBuffer& out)
    {
        out.Reset();
        if (index < 0)
            return IMAGE_ERROR_INVALID_SIZE;

        // --- Multi-frame: dispatch non-zero frames to specialized readers ---
        if (index > 0) {
            int channels = channels_;
            int ret = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;

            if (desc_ == "gif" || format_ == imageinfo::kFormatGif)
                ret = GifDecodeFrame(gifHandle_, index, out, channels);
            else if (desc_ == "tiff" || desc_ == "tif" || format_ == imageinfo::kFormatTiff)
                ret = TiffDecode(tiffHandle_, index, out);

            if (ret == IMAGE_ERROR_OK) {
                width_ = out.width;
                height_ = out.height;
                channels_ = out.channels;
            }
            return ret;
        }

        // --- index == 0: unified format dispatch (all formats) ---
        Image::ImageBuffer buf;
        int result = IMAGE_ERROR_OK;

        // PpmRead re-derives the actual type from the file magic; the passed
        // type is only a hint for the expected family (P4/P5/P6).
        if (desc_ == "pbm" || format_ == imageinfo::kFormatPbm) {
            int type = PPMType_FMT_P4;
            result = PpmRead(fileName_.c_str(), buf, type);
        }
        else if (desc_ == "pgm" || format_ == imageinfo::kFormatPgm) {
            int type = PPMType_FMT_P5;
            result = PpmRead(fileName_.c_str(), buf, type);
        }
        else if (desc_ == "ppm" || format_ == imageinfo::kFormatPpm) {
            int type = PPMType_FMT_P6;
            result = PpmRead(fileName_.c_str(), buf, type);
        }
#ifdef HAS_LIBRAW
        else if (desc_ == "cr2" || desc_ == "nef" || desc_ == "arw" ||
                 desc_ == "dng" || desc_ == "orf" || desc_ == "rw2" ||
                 desc_ == "pef" || desc_ == "raf" || desc_ == "srw" ||
                 desc_ == "crw" || format_ == imageinfo::kFormatRaw) {
            result = RawRead(fileName_.c_str(), buf);
        }
#endif
        else if (desc_ == "tiff" || desc_ == "tif" || format_ == imageinfo::kFormatTiff) {
            if (tiffHandle_) { TiffUnload(tiffHandle_); tiffHandle_ = nullptr; }
            tiffHandle_ = TiffLoad(fileName_.c_str());
            if (!tiffHandle_)
                result = IMAGE_ERROR_FILE_OPEN_FAILED;
            else
                result = TiffDecode(tiffHandle_, 0, buf);
        }
        else if (desc_ == "gif" || format_ == imageinfo::kFormatGif) {
            if (gifHandle_) { GifUnload(gifHandle_); gifHandle_ = nullptr; }
            gifHandle_ = GifLoad(fileName_.c_str());
            if (!gifHandle_) {
                result = IMAGE_ERROR_FILE_READ_FAILED;
            } else {
                int channels = 0;
                result = GifDecodeFrame(gifHandle_, 0, buf, channels);
            }
        }
        else if (desc_ == "xbm") {
            result = XbmRead(fileName_.c_str(), buf)
                ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
        else if (desc_ == "xpm") {
            result = XpmRead(fileName_.c_str(), buf)
                ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
        else if (desc_ == "svg" || format_ == imageinfo::kFormatSvg) {
            result = SvgRead(fileName_.c_str(), buf)
                ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
#ifdef HAS_LIBWEBP
        else if (desc_ == "webp" || format_ == imageinfo::kFormatWebp) {
            result = WebpRead(fileName_.c_str(), buf);
        }
#endif
        else if (desc_ == "heif" || desc_ == "heic" || format_ == imageinfo::kFormatHeic ||
                 desc_ == "avif" || format_ == imageinfo::kFormatAvif) {
            result = HeifRead(fileName_.c_str(), buf);
        }
        else if (desc_ == "hdr" || format_ == imageinfo::kFormatHdr) {
            result = Hdr2SdrRead(fileName_.c_str(), buf);
        }
        else if (desc_ == "qoi" || format_ == imageinfo::kFormatQoi) {
            result = QoiRead(fileName_.c_str(), buf);
        }
        else if (desc_ == "ico" || desc_ == "cur" ||
                 format_ == imageinfo::kFormatIco || format_ == imageinfo::kFormatCur) {
            result = IcoRead(fileName_.c_str(), buf);
        }
        else if (desc_ == "icns" || format_ == imageinfo::kFormatIcns) {
            result = IcnsRead(fileName_.c_str(), buf);
        }
        else if (desc_ == "dds" || format_ == imageinfo::kFormatDds) {
            result = DdsRead(fileName_.c_str(), buf);
        }
        else if (desc_ == "ktx" || format_ == imageinfo::kFormatKtx) {
            result = KtxRead(fileName_.c_str(), buf);
        }
        else {
            result = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            LOGW("Failed to load image: %s (code %d),change to stb_image as backend",
                 fileName_.c_str(), result);
        }

        // stb_image fallback: JPEG, PNG, BMP, TGA, PSD, HDR — also retries
        // files the specialized readers failed to decode.
        if (result != IMAGE_ERROR_OK) {
            int width = 0, height = 0, channels = 0;
            unsigned char* img = stbi_load(fileName_.c_str(), &width, &height,
                                           &channels, 0);
            if (img) {
                const size_t bytes = static_cast<size_t>(width) * height * channels;
                std::shared_ptr<void> owner(img, [](void* p) { stbi_image_free(p); });
                buf = Image::ImageBuffer::Wrap(img, bytes, width, height,
                                               channels, 0, std::move(owner));
                if (buf.Valid()) {
                    LOGI("load image: %s with %d x %d,channels is %d",
                         fileName_.c_str(), width, height, channels);
                    result = IMAGE_ERROR_OK;
                } else {
                    result = IMAGE_ERROR_INVALID_SIZE;
                }
            } else {
                result = IMAGE_ERROR_FILE_READ_FAILED;
                LOGE("load image: %s err with code %d", fileName_.c_str(), result);
            }
        }

        if (result == IMAGE_ERROR_OK && buf.Valid()) {
            width_ = buf.width;
            height_ = buf.height;
            channels_ = buf.channels;
            out = std::move(buf);
            return IMAGE_ERROR_OK;
        }

        if (result == IMAGE_ERROR_OK)
            result = IMAGE_ERROR_INTERNAL;
        LOGE("Failed to load image: %s (code %d)", fileName_.c_str(), result);
        return result;
    }

    int ImageReader::GetFrameCount() const
    {
        if (desc_ == "gif" || format_ == imageinfo::kFormatGif)
            return GifGetFrameCount(gifHandle_);
        if (desc_ == "tiff" || desc_ == "tif" || format_ == imageinfo::kFormatTiff)
            return TiffGetFrameCount(tiffHandle_);
        return 1;
    }

    int ImageReader::GetFrameDelay(int index) const
    {
        if (desc_ == "gif" || format_ == imageinfo::kFormatGif)
            return GifGetFrameDelay(gifHandle_, index);
        return 0;
    }

    bool ImageWriter::Write(const std::string& filename,
        const unsigned char* data, int width, int height, int channels)
    {
        std::string extension = ImageUtils::GetFileExtension(filename);
        int ret = -1;

        if (extension == "jpg" || extension == "jpeg" || desc_ == "jpg" || desc_ == "jpeg") {
            ret = stbi_write_jpg(filename.c_str(), width, height, channels, data, 80);
            if (!ret) { LOGE("stbi_write_jpg failed: %s", filename.c_str()); return false; }
        }
        else if (extension == "ppm" || desc_ == "ppm") {
            ret = PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P6, (unsigned char*)data);
            if (ret != IMAGE_ERROR_OK) { LOGE("PpmWrite failed: %s", filename.c_str()); return false; }
        }
        else if (extension == "pgm" || desc_ == "pgm") {
            ret = PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P5, (unsigned char*)data);
            if (ret != IMAGE_ERROR_OK) { LOGE("PpmWrite failed: %s", filename.c_str()); return false; }
        }
        else if (extension == "pbm" || desc_ == "pbm") {
            ret = PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P4, (unsigned char*)data);
            if (ret != IMAGE_ERROR_OK) { LOGE("PpmWrite failed: %s", filename.c_str()); return false; }
        }
        else if (extension == "bmp" || desc_ == "bmp") {
            ret = stbi_write_bmp(filename.c_str(), width, height, channels, data);
            if (!ret) { LOGE("stbi_write_bmp failed: %s", filename.c_str()); return false; }
        }
        else if (extension == "tga" || desc_ == "tga") {
            ret = stbi_write_tga(filename.c_str(), width, height, channels, data);
            if (!ret) { LOGE("stbi_write_tga failed: %s", filename.c_str()); return false; }
        }
        else if (extension == "tiff" || extension == "tif" || desc_ == "tiff") {
            TiffWriteCtx w = TiffBeginWrite(filename.c_str(), width, height, channels);
            if (!w) { LOGE("TiffBeginWrite failed: %s", filename.c_str()); return false; }
            ret = TiffAddPage(w, (unsigned char*)data);
            if (ret == IMAGE_ERROR_OK)
                ret = TiffEndWrite(w);
            else
                TiffEndWrite(w);
            if (ret != IMAGE_ERROR_OK) { LOGE("TIFF write failed: %s", filename.c_str()); return false; }
        }
        else if (extension == "gif" || desc_ == "gif") {
            GifWriteCtx w = GifBeginWrite(filename.c_str(), width, height);
            if (!w) { LOGE("GifBeginWrite failed: %s", filename.c_str()); return false; }
            ret = GifAddFrame(w, (unsigned char*)data, width, height, channels, 0);
            if (ret == IMAGE_ERROR_OK)
                ret = GifEndWrite(w);
            else
                GifEndWrite(w);
            if (ret != IMAGE_ERROR_OK) { LOGE("GIF write failed: %s", filename.c_str()); return false; }
        }
        else if (extension == "png" || desc_ == "png") {
            ret = stbi_write_png(filename.c_str(), width, height, channels, data, width * channels);
            if (!ret) { LOGE("stbi_write_png failed: %s", filename.c_str()); return false; }
        }
        else if (extension == "qoi" || desc_ == "qoi") {
            ret = QoiWrite(filename.c_str(), width, height, channels, data);
            if (ret != IMAGE_ERROR_OK) { LOGE("QoiWrite failed: %s", filename.c_str()); return false; }
        }
#ifdef HAS_LIBWEBP
        else if (extension == "webp" || desc_ == "webp") {
            ret = WebpWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
            if (ret != IMAGE_ERROR_OK) { LOGE("WebpWrite failed: %s", filename.c_str()); return false; }
        }
#endif
        else if (extension == "xbm" || desc_ == "xbm") {
            if (!XbmWrite(filename.c_str(), width, height, (unsigned char*)data)) {
                LOGE("XbmWrite failed: %s", filename.c_str()); return false;
            }
        }
        else if (extension == "xpm" || desc_ == "xpm") {
            if (!XpmWrite(filename.c_str(), width, height, channels, (unsigned char*)data)) {
                LOGE("XpmWrite failed: %s", filename.c_str()); return false;
            }
        }
        else if (extension == "heif" || extension == "heic" || desc_ == "heif") {
            LOGE("HEIC/HEIF write is not supported: HEVC encoder is not bundled: %s",
                 filename.c_str());
            return false;
        }
        else if (extension == "avif" || desc_ == "avif") {
            ret = HeifWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
            if (ret != IMAGE_ERROR_OK) { LOGE("HeifWrite failed: %s", filename.c_str()); return false; }
        }
        else {
            LOGE("unsupported format for write: %s", filename.c_str());
            return false;
        }
        return true;
    }

    bool ImageWriter::Write(const std::string& filename,
                            const Image::ImageBuffer& image)
    {
        if (!image.Valid())
            return false;

        if (image.IsHighBitDepth())
            return Write16(filename, image);

        const size_t rowBytes = Image::ImageBuffer::TightStride(
            image.width, image.channels);
        const size_t stride = image.stride ? image.stride : rowBytes;

        if (stride == rowBytes)
            return Write(filename, image.data, image.width, image.height,
                         image.channels);

        std::vector<unsigned char> tight(rowBytes * static_cast<size_t>(image.height));
        for (int y = 0; y < image.height; ++y)
            memcpy(tight.data() + static_cast<size_t>(y) * rowBytes,
                   image.Row(y), rowBytes);

        return Write(filename, tight.data(), image.width, image.height,
                     image.channels);
    }

    bool ImageWriter::SupportsHighBitDepthWrite()
    {
        return HeifWrite16Supported();
    }

    bool ImageWriter::Write16(const std::string& filename, int width, int height,
        const uint16_t* samples, const HeifWrite16Options* options)
    {
        const int ret = HeifWrite16(filename.c_str(), width, height, samples,
                                    options);
        if (ret != IMAGE_ERROR_OK)
        {
            const char* detail = HeifWrite16LastError();
            LOGE("HeifWrite16 failed: %s (%s)", filename.c_str(),
                 (detail && detail[0]) ? detail : ImageErrorToString(ret));
            return false;
        }
        return true;
    }

    bool ImageWriter::Write16(const std::string& filename,
        const Image::ImageBuffer& image, const Image::ImageColorInfo* color,
        const HeifWrite16Options* options)
    {
        if (!image.Valid() || !image.IsHighBitDepth())
            return false;
        if (image.channels != 3 && image.channels != 4)
            return false;

        const std::size_t rowSamples =
            static_cast<std::size_t>(image.width) *
            static_cast<std::size_t>(image.channels);
        const std::size_t tightRowBytes = rowSamples * sizeof(uint16_t);
        const std::size_t stride = image.stride ? image.stride : tightRowBytes;
        const std::size_t expectedBytes =
            tightRowBytes * static_cast<std::size_t>(image.height);
        if (stride < tightRowBytes || image.size < expectedBytes)
            return false;

        if (options != nullptr)
        {
            if (stride == tightRowBytes)
                return Write16(filename, image.width, image.height,
                               image.Data16(), options);

            std::vector<uint16_t> tight(rowSamples *
                                        static_cast<std::size_t>(image.height));
            for (int y = 0; y < image.height; ++y)
                memcpy(tight.data() + static_cast<std::size_t>(y) * rowSamples,
                       image.Row16(y), tightRowBytes);
            return Write16(filename, image.width, image.height,
                           tight.data(), options);
        }

        // Derive options from the buffer so a HeifRead16 result round-trips
        // without re-specifying its bit depth and color metadata.
        HeifWrite16Options derived{};
        derived.struct_size = static_cast<int>(sizeof(HeifWrite16Options));
        derived.quality = 90;
        derived.speed = 6;
        derived.full_chroma = 1;
        derived.bit_depth = (image.bitDepth == 12) ? 12 : 10;
        derived.channels = image.channels;
        const bool hasColorProfile = color != nullptr && color->transferCode > 0;
        derived.transfer = hasColorProfile ? color->transferCode : 1;  // BT.709
        derived.color_primaries = hasColorProfile ? color->colorPrimaries : 1;
        derived.matrix_coefficients = hasColorProfile
            ? color->matrixCoefficients : 1;
        derived.full_range = hasColorProfile ? (color->fullRange ? 1 : 0) : 1;
        derived.peak_nits = color ? color->sourcePeakNits : 0.0f;
        derived.min_nits =
            (color && color->minDisplayMasteringLuminance > 0.0)
                ? static_cast<float>(color->minDisplayMasteringLuminance)
                : 0.005f;

        if (stride == tightRowBytes)
            return Write16(filename, image.width, image.height,
                           image.Data16(), &derived);

        std::vector<uint16_t> tight(rowSamples *
                                    static_cast<std::size_t>(image.height));
        for (int y = 0; y < image.height; ++y)
            memcpy(tight.data() + static_cast<std::size_t>(y) * rowSamples,
                   image.Row16(y), tightRowBytes);
        return Write16(filename, image.width, image.height,
                       tight.data(), &derived);
    }
}
