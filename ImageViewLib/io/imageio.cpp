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

namespace NsImageIO
{
    bool ImageReader::load(const std::string& filename)
    {
        m_fileName = filename;
        auto info = imageinfo::parse<imageinfo::FilePathReader>(filename);
        m_format = info.format();
        if (m_format != imageinfo::kFormatUnknown) {
            m_width  = info.size().width;
            m_height = info.size().height;
        }
        m_fileSize = NsUtils::getFileSize(filename);
        m_desc = NsUtils::getFileExtension(filename);
        return (m_format != imageinfo::kFormatUnknown);
    }

    // Convenience: reads the first frame — delegates to readFrame(0).
    int ImageReader::readFrame(unsigned char*& buffer)
    {
        return readFrame(0, buffer);
    }

    int ImageReader::readFrame(int index, unsigned char*& buffer)
    {
        if (index < 0) {
            buffer = NULL;
            return IMAGE_ERROR_INVALID_SIZE;
        }

        // --- Multi-frame: dispatch non-zero frames to specialized readers ---
        if (index > 0) {
            int w = m_width, h = m_height, ch = m_channels;

            if (m_desc == "gif" || m_format == imageinfo::kFormatGif) {
                int ret = GifDecodeFrame(m_gifHandle, index, buffer, w, h, ch);
                if (ret == IMAGE_ERROR_OK)
                    { m_width = w; m_height = h; m_channels = ch; }
                return ret;
            }
            if (m_desc == "tiff" || m_desc == "tif" || m_format == imageinfo::kFormatTiff) {
                int ret = TiffDecode(m_tiffHandle, index, buffer, w, h, ch);
                if (ret == IMAGE_ERROR_OK)
                    { m_width = w; m_height = h; m_channels = ch; }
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
        if (m_desc == "pbm" || m_format == imageinfo::kFormatPbm) {
            int type = PPMType_FMT_P4;
            result = PpmRead(m_fileName.c_str(), m_width, m_height, m_channels, type, img);
        }
        else if (m_desc == "pgm" || m_format == imageinfo::kFormatPgm) {
            int type = PPMType_FMT_P5;
            result = PpmRead(m_fileName.c_str(), m_width, m_height, m_channels, type, img);
        }
        else if (m_desc == "ppm" || m_format == imageinfo::kFormatPpm) {
            int type = PPMType_FMT_P6;
            result = PpmRead(m_fileName.c_str(), m_width, m_height, m_channels, type, img);
        }
#ifdef HAS_LIBRAW
        else if (m_desc == "cr2" || m_desc == "nef" || m_desc == "arw" ||
                 m_desc == "dng" || m_desc == "orf" || m_desc == "rw2" ||
                 m_desc == "pef" || m_desc == "raf" || m_desc == "srw" ||
                 m_desc == "crw" || m_format == imageinfo::kFormatRaw) {
            result = RawRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
#endif
        else if (m_desc == "tiff" || m_desc == "tif" || m_format == imageinfo::kFormatTiff) {
            // Close previous handle if re-reading
            if (m_tiffHandle) { TiffUnload(m_tiffHandle); m_tiffHandle = nullptr; }
            m_tiffHandle = TiffLoad(m_fileName.c_str());
            if (!m_tiffHandle) {
                result = IMAGE_ERROR_FILE_OPEN_FAILED;
            } else {
                m_width  = TiffGetWidth(m_tiffHandle);
                m_height = TiffGetHeight(m_tiffHandle);
                m_channels = TiffGetChannels(m_tiffHandle);
                result = TiffDecode(m_tiffHandle, 0, img,
                                    m_width, m_height, m_channels);
            }
        }
        else if (m_desc == "gif" || m_format == imageinfo::kFormatGif) {
            // Close previous handle if re-reading
            if (m_gifHandle) { GifUnload(m_gifHandle); m_gifHandle = nullptr; }
            m_gifHandle = GifLoad(m_fileName.c_str());
            if (!m_gifHandle) {
                result = IMAGE_ERROR_FILE_READ_FAILED;
            } else {
                m_width  = GifGetWidth(m_gifHandle);
                m_height = GifGetHeight(m_gifHandle);
                result = GifDecodeFrame(m_gifHandle, 0, img,
                                        m_width, m_height, m_channels);
            }
        }
        else if (m_desc == "xbm") {
            bool ok = XbmRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
            result = ok ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
        else if (m_desc == "xpm") {
            bool ok = XpmRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
            result = ok ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
        else if (m_desc == "svg" || m_format == imageinfo::kFormatSvg) {
            bool ok = SvgRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
            result = ok ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
#ifdef HAS_LIBWEBP
        else if (m_desc == "webp" || m_format == imageinfo::kFormatWebp) {
            result = WebpRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
#endif
        else if (m_desc == "heif" || m_desc == "heic" || m_format == imageinfo::kFormatHeic ||
                 m_desc == "avif" || m_format == imageinfo::kFormatAvif) {
            result = HeifRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
        else if (m_desc == "qoi" || m_format == imageinfo::kFormatQoi) {
            result = QoiRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
        else if (m_desc == "ico" || m_desc == "cur" ||
                 m_format == imageinfo::kFormatIco || m_format == imageinfo::kFormatCur) {
            result = IcoRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
        else if (m_desc == "icns" || m_format == imageinfo::kFormatIcns) {
            result = IcnsRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
        else if (m_desc == "dds" || m_format == imageinfo::kFormatDds) {
            result = DdsRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
        else if (m_desc == "ktx" || m_format == imageinfo::kFormatKtx) {
            result = KtxRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
        else
        {
            // no specialized reader matched — fall through to stb_image
            result = IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
            LOGW("Failed to load image: %s (code %d),change to stb_image as backend", m_fileName.c_str(), result);
        }

        // stb_image fallback: JPEG, PNG, BMP, TGA, PSD, HDR — also retries
        // files the specialized readers failed to decode
        if (result != IMAGE_ERROR_OK)
        {
            // Owns the decoded pixel buffer (stb_image) for this reader
            // instance; freed on re-decode or when the reader is destroyed.
            img = stbi_load(m_fileName.c_str(), &m_width, &m_height, &m_channels, 0);
            if (img) {
                m_ownBuf = std::shared_ptr<unsigned char>(img, stbi_image_free);
                result = IMAGE_ERROR_OK;
            } else {
                result = IMAGE_ERROR_FILE_READ_FAILED;
            }
        }

        if (result == IMAGE_ERROR_OK && img != NULL) {
            buffer = img;
            return IMAGE_ERROR_OK;
        } else {
            buffer = NULL;
            if (result == IMAGE_ERROR_OK) result = IMAGE_ERROR_INTERNAL;
            LOGE("Failed to load image: %s (code %d)", m_fileName.c_str(), result);
            return result;
        }
    }

    int ImageReader::getFrameCount() const
    {
        if (m_desc == "gif" || m_format == imageinfo::kFormatGif)
            return GifGetFrameCount(m_gifHandle);
        if (m_desc == "tiff" || m_desc == "tif" || m_format == imageinfo::kFormatTiff)
            return TiffGetFrameCount(m_tiffHandle);
        return 1;
    }

    int ImageReader::getFrameDelay(int index) const
    {
        if (m_desc == "gif" || m_format == imageinfo::kFormatGif)
            return GifGetFrameDelay(m_gifHandle, index);
        return 0;
    }

    bool ImageWriter::write(const std::string& filename,
        const unsigned char* data, int width, int height, int channels)
    {
        std::string subfix = NsUtils::getFileExtension(filename);
        int ret = -1;

        if (subfix == "jpg" || subfix == "jpeg" || m_desc == "jpg" || m_desc == "jpeg") {
            ret = stbi_write_jpg(filename.c_str(), width, height, channels, data, 80);
            if (!ret) { LOGE("stbi_write_jpg failed: %s", filename.c_str()); return false; }
        }
        else if (subfix == "ppm" || m_desc == "ppm") {
            PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P6, (unsigned char*)data);
        }
        else if (subfix == "pgm" || m_desc == "pgm") {
            PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P5, (unsigned char*)data);
        }
        else if (subfix == "pbm" || m_desc == "pbm") {
            PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P4, (unsigned char*)data);
        }
        else if (subfix == "bmp" || m_desc == "bmp") {
            ret = stbi_write_bmp(filename.c_str(), width, height, channels, data);
            if (!ret) { LOGE("stbi_write_bmp failed: %s", filename.c_str()); return false; }
        }
        else if (subfix == "tiff" || subfix == "tif" || m_desc == "tiff") {
            TiffWriteCtx w = TiffBeginWrite(filename.c_str(), width, height, channels);
            if (w) {
                TiffAddPage(w, (unsigned char*)data);
                TiffEndWrite(w);
            }
        }
        else if (subfix == "gif" || m_desc == "gif") {
            GifWriteCtx w = GifBeginWrite(filename.c_str(), width, height);
            if (w) {
                GifAddFrame(w, (unsigned char*)data, width, height, channels, 0);
                GifEndWrite(w);
            }
        }
        else if (subfix == "png" || m_desc == "png") {
            ret = stbi_write_png(filename.c_str(), width, height, channels, data, width * channels);
            if (!ret) { LOGE("stbi_write_png failed: %s", filename.c_str()); return false; }
        }
#ifdef HAS_LIBWEBP
        else if (subfix == "webp" || m_desc == "webp") {
            ret = WebpWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
            if (ret != IMAGE_ERROR_OK) { LOGE("WebpWrite failed: %s", filename.c_str()); return false; }
        }
#endif
        else if (subfix == "xbm" || m_desc == "xbm") {
            XbmWrite(filename.c_str(), width, height, (unsigned char*)data);
        }
        else if (subfix == "xpm" || m_desc == "xpm") {
            XpmWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
        }
        else if (subfix == "heif" || subfix == "heic" || subfix == "avif") {
            HeifWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
        }
        else {
            LOGE("unsupported format for write: %s", filename.c_str());
            return false;
        }
        return true;
    }
}
