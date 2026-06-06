#include "imageio.h"
#include "imageutils.h"
#include "imageinfo.h"
#include "imageppm.h"
#include "imagetiff.h"
#include "imagegif.h"
#include "imagexpm.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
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

    int ImageReader::readData(unsigned char*& buffer)
    {
        unsigned char* img = NULL;
        int result = IMAGE_ERROR_OK;

        if (m_desc == "pbm" || m_format == imageinfo::kFormatPbm) {
            int type = PPMType_FMT_P4;
            result = PpmRead(m_fileName.c_str(), m_width, m_height, m_channels, type, img);
        }
        else if (m_desc == "tiff" || m_desc == "tif" || m_format == imageinfo::kFormatTiff) {
            result = TiffRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
        else if (m_desc == "gif" || m_format == imageinfo::kFormatGif) {
            result = GifRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
        }
        else if (m_desc == "xbm") {
            bool ok = XbmRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
            result = ok ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
        else if (m_desc == "xpm") {
            bool ok = XpmRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
            result = ok ? IMAGE_ERROR_OK : IMAGE_ERROR_FILE_READ_FAILED;
        }
        else {
            static std::shared_ptr<unsigned char> m_shared_buf = nullptr;
            // stb_image fallback: JPEG, PNG, BMP, TGA, PSD, HDR
            img = stbi_load(m_fileName.c_str(), &m_width, &m_height, &m_channels, 0);
            if (img) {
                m_shared_buf = std::shared_ptr<unsigned char>(img, stbi_image_free);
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
        else if (subfix == "tiff" || m_desc == "tiff") {
            TiffWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
        }
        else if (subfix == "png" || m_desc == "png") {
            ret = stbi_write_png(filename.c_str(), width, height, channels, data, width * channels);
            if (!ret) { LOGE("stbi_write_png failed: %s", filename.c_str()); return false; }
        }
        else if (m_desc == "xbm") {
            XbmWrite(filename.c_str(), width, height, (unsigned char*)data);
        }
        else if (m_desc == "xpm") {
            XpmWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
        }
        else {
            LOGE("unsupported format for write: %s", filename.c_str());
            return false;
        }
        return true;
    }
}
