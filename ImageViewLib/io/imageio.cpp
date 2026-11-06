#include "imageio.h"
#include "imageutils.h"
#include "imageinfo.h"
#include "imageppm.h"
#include "imagetiff.h"
#include "imagegif.h"
#include "imagexpm.h"
#include "imagewebp.h"
#include "imageheif.h"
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
// nanosvg implementations are compiled exactly once, in this TU.
// (This nanosvg revision names the rasterizer macro NANOSVGRAST_*.)
#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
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
        return (format_ != imageinfo::kFormatUnknown);
    }

    // Convenience: reads the first frame — delegates to ReadFrame(0).
    int ImageReader::ReadFrame(unsigned char*& buffer)
    {
        return ReadFrame(0, buffer);
    }

    int ImageReader::ReadFrame(int index, unsigned char*& buffer)
    {
        if (index < 0) {
            buffer = NULL;
            return IMAGE_ERROR_INVALID_SIZE;
        }

        // --- Multi-frame: dispatch non-zero frames to specialized readers ---
        if (index > 0) {
            int w = width_, h = height_, ch = channels_;

            if (desc_ == "gif" || format_ == imageinfo::kFormatGif) {
                int ret = GifDecodeFrame(gifHandle_, index, buffer, w, h, ch);
                if (ret == IMAGE_ERROR_OK)
                    { width_ = w; height_ = h; channels_ = ch; }
                return ret;
            }
            if (desc_ == "tiff" || desc_ == "tif" || format_ == imageinfo::kFormatTiff) {
                int ret = TiffDecode(tiffHandle_, index, buffer, w, h, ch);
                if (ret == IMAGE_ERROR_OK)
                    { width_ = w; height_ = h; channels_ = ch; }
                return ret;
            }

            buffer = NULL;
            return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
        }

        // --- index == 0: unified format dispatch (all formats) ---
        unsigned char* img = NULL;
        int result = IMAGE_ERROR_OK;

        // PpmRead re-derives the actual type from the file magic; the passed
        // type is only a hint for the expected family (P4/P5/P6).
        if (desc_ == "pbm" || format_ == imageinfo::kFormatPbm) {
            int type = PPMType_FMT_P4;
            result = PpmRead(fileName_.c_str(), width_, height_, channels_, type, img);
        }
        else if (desc_ == "pgm" || format_ == imageinfo::kFormatPgm) {
            int type = PPMType_FMT_P5;
            result = PpmRead(fileName_.c_str(), width_, height_, channels_, type, img);
        }
        else if (desc_ == "ppm" || format_ == imageinfo::kFormatPpm) {
            int type = PPMType_FMT_P6;
            result = PpmRead(fileName_.c_str(), width_, height_, channels_, type, img);
        }
#ifdef HAS_LIBRAW
        else if (desc_ == "cr2" || desc_ == "nef" || desc_ == "arw" ||
                 desc_ == "dng" || desc_ == "orf" || desc_ == "rw2" ||
                 desc_ == "pef" || desc_ == "raf" || desc_ == "srw" ||
                 desc_ == "crw" || format_ == imageinfo::kFormatRaw) {
            result = RawRead(fileName_.c_str(), width_, height_, channels_, img);
        }
#endif
        else if (desc_ == "tiff" || desc_ == "tif" || format_ == imageinfo::kFormatTiff) {
            // Close previous handle if re-reading
            if (tiffHandle_) { TiffUnload(tiffHandle_); tiffHandle_ = nullptr; }
            tiffHandle_ = TiffLoad(fileName_.c_str());
            if (!tiffHandle_) {
                result = IMAGE_ERROR_FILE_OPEN_FAILED;
            } else {
                width_  = TiffGetWidth(tiffHandle_);
                height_ = TiffGetHeight(tiffHandle_);
                channels_ = TiffGetChannels(tiffHandle_);
                result = TiffDecode(tiffHandle_, 0, img,
                                    width_, height_, channels_);
            }
        }
        else if (desc_ == "gif" || format_ == imageinfo::kFormatGif) {
            // Close previous handle if re-reading
            if (gifHandle_) { GifUnload(gifHandle_); gifHandle_ = nullptr; }
            gifHandle_ = GifLoad(fileName_.c_str());
            if (!gifHandle_) {
                result = IMAGE_ERROR_FILE_READ_FAILED;
            } else {
                width_  = GifGetWidth(gifHandle_);
                height_ = GifGetHeight(gifHandle_);
                result = GifDecodeFrame(gifHandle_, 0, img,
                                        width_, height_, channels_);
            }
        }
        else if (desc_ == "xbm") {
            bool ok = XbmRead(fileName_.c_str(), width_, height_, channels_, img);
            result = ok ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
        else if (desc_ == "xpm") {
            bool ok = XpmRead(fileName_.c_str(), width_, height_, channels_, img);
            result = ok ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
        else if (desc_ == "svg" || format_ == imageinfo::kFormatSvg) {
            bool ok = SvgRead(fileName_.c_str(), width_, height_, channels_, img);
            result = ok ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
#ifdef HAS_LIBWEBP
        else if (desc_ == "webp" || format_ == imageinfo::kFormatWebp) {
            result = WebpRead(fileName_.c_str(), width_, height_, channels_, img);
        }
#endif
        else if (desc_ == "heif" || desc_ == "heic" || format_ == imageinfo::kFormatHeic ||
                 desc_ == "avif" || format_ == imageinfo::kFormatAvif) {
            result = HeifRead(fileName_.c_str(), width_, height_, channels_, img);
        }
        else if (desc_ == "qoi" || format_ == imageinfo::kFormatQoi) {
            result = QoiRead(fileName_.c_str(), width_, height_, channels_, img);
        }
        else if (desc_ == "ico" || desc_ == "cur" ||
                 format_ == imageinfo::kFormatIco || format_ == imageinfo::kFormatCur) {
            result = IcoRead(fileName_.c_str(), width_, height_, channels_, img);
        }
        else if (desc_ == "icns" || format_ == imageinfo::kFormatIcns) {
            result = IcnsRead(fileName_.c_str(), width_, height_, channels_, img);
        }
        else if (desc_ == "dds" || format_ == imageinfo::kFormatDds) {
            result = DdsRead(fileName_.c_str(), width_, height_, channels_, img);
        }
        else if (desc_ == "ktx" || format_ == imageinfo::kFormatKtx) {
            result = KtxRead(fileName_.c_str(), width_, height_, channels_, img);
        }
        else
        {
            // no specialized reader matched — fall through to stb_image
            result = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            LOGW("Failed to load image: %s (code %d),change to stb_image as backend", fileName_.c_str(), result);
        }

        // stb_image fallback: JPEG, PNG, BMP, TGA, PSD, HDR — also retries
        // files the specialized readers failed to decode
        if (result != IMAGE_ERROR_OK)
        {
            // Owns the decoded pixel buffer (stb_image) for this reader
            // instance; freed on re-decode or when the reader is destroyed.
            img = stbi_load(fileName_.c_str(), &width_, &height_, &channels_, 0);
            if (img) {
                ownBuf_ = std::shared_ptr<unsigned char>(img, stbi_image_free);
                LOGI("load image: %s with %d x %d,channels is %d", fileName_.c_str(), width_, height_, channels_);
                result = IMAGE_ERROR_OK;
            } else {
                result = IMAGE_ERROR_FILE_READ_FAILED;
                LOGE("load image: %s err with code %d",fileName_.c_str(),result);
            }
        }

        if (result == IMAGE_ERROR_OK && img != NULL) {
            buffer = img;
            return IMAGE_ERROR_OK;
        } else {
            buffer = NULL;
            if (result == IMAGE_ERROR_OK) result = IMAGE_ERROR_INTERNAL;
            LOGE("Failed to load image: %s (code %d)", fileName_.c_str(), result);
            return result;
        }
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
        else if (extension == "heif" || extension == "heic" || extension == "avif") {
            ret = HeifWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
            if (ret != IMAGE_ERROR_OK) { LOGE("HeifWrite failed: %s", filename.c_str()); return false; }
        }
        else {
            LOGE("unsupported format for write: %s", filename.c_str());
            return false;
        }
        return true;
    }
}
