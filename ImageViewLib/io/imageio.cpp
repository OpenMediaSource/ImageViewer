#include "imageio.h"
#include "imageutils.h"
#include "imageinfo.h"
#include "imageppm.h"
#include "imagetiff.h"
#include "imagexpm.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <iostream>
#include <memory>
namespace NsImageIO
{
	// Override all pure virtual functions from ImageReader
	bool ImageReader::load(const std::string& filename) {
		m_fileName = filename;
		auto info = imageinfo::parse<imageinfo::FilePathReader>(filename);
		m_format = info.format();
		if (m_format != imageinfo::kFormatUnknown)
		{
			m_width = info.size().width;
			m_height = info.size().height;
		}
		m_fileSize = NsUtils::getFileSize(filename);
		m_desc = NsUtils::getFileExtension(filename);
	}
	bool ImageReader::readData(unsigned char*& buffer) {
		unsigned char* img = NULL;
		if (m_desc == "pbm" || m_format == imageinfo::kFormatPbm)
		{
			int type = PPMType_FMT_P4;
			PpmRead(m_fileName.c_str(), m_width, m_height, m_channels, type, img);
		}
		else if (m_desc == "tiff" || m_format == imageinfo::kFormatTiff)
		{
			TiffRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
		}
		else if (m_desc == "xbm")
		{
			XbmRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
		}
		else if (m_desc == "xpm")
		{
			XpmRead(m_fileName.c_str(), m_width, m_height, m_channels, img);
		}
		else
		{
			img = stbi_load(m_fileName.c_str(), &m_width, &m_height, &m_channels, 0);
			if (img)
			{
				if (m_shared_buf == nullptr)
				{
					m_shared_buf = std::make_shared<unsigned char>(img, [](unsigned char* p) {
						free(p);
						});
				}
				else
				{
					m_shared_buf.reset(img, [](unsigned char* p) {
						free(p);
						});
				}
				buffer = img;
			}
		}
		if (!img)
		{
			std::cerr << "Error: Failed to load image :" << m_fileName << std::endl;
			return false;
		}
		return true;
	}
	bool ImageWriter::write(const std::string& filename,
		const unsigned char* data,
		int width,
		int height,
		int channels)
	{
		std::string subfix = NsUtils::getFileExtension(filename);
		int ret = -1;
		if (subfix.compare("jpg") == 0 ||
			subfix.compare("jpeg") == 0 ||
			m_desc.compare("jpg") == 0 ||
			m_desc.compare("jpeg") == 0)
		{
#if 0
			ret = tje_encode_to_file_at_quality(filename.c_str(), 80, width, height, channels, data);
#else
			ret = stbi_write_jpg(filename.c_str(), width, height, channels, data, 80);
			if (!ret) {
				std::cout << "stbi_write_jpg write " << filename << " failed" << std::endl;
				return false;
			}
#endif
		}
		else if (subfix.compare("ppm") == 0 ||
			m_desc.compare("ppm") == 0)
		{
			PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P6, (unsigned char*)data);
		}
		else if (subfix.compare("pgm") == 0 ||
			m_desc.compare("pgm") == 0)
		{
			PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P5, (unsigned char*)data);
		}
		else if (subfix.compare("pbm") == 0 ||
			m_desc.compare("pbm") == 0)
		{
			PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P4, (unsigned char*)data);
		}
		else if (subfix.compare("bmp") == 0 ||
			m_desc.compare("bmp") == 0)
		{
			ret = stbi_write_bmp(filename.c_str(), width, height, channels, data);
			if (!ret) {
				std::cout << "stbi_write_bmp write " << filename << " failed" << std::endl;
				return false;
			}
		}
		else if (subfix.compare("tiff") == 0 ||
			m_desc.compare("tiff") == 0)
		{
			TiffWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
		}
		else if (subfix.compare("png") == 0 ||
			m_desc.compare("png") == 0)
		{
			ret = stbi_write_png(filename.c_str(), width, height, channels, data, width * channels);
			if (!ret) {
				std::cout << "stbi_write_png write " << filename << " failed" << std::endl;
				return false;
			}
		}
		else if (m_desc == "xbm")
		{
			XbmWrite(filename.c_str(), width, height, (unsigned char*)data);
		}
		else if (m_desc == "xpm")
		{
			XpmWrite(filename.c_str(), width, height, channels, (unsigned char*)data);
		}
		else
		{
			std::cerr << "Error: Failed to write image :" << filename << std::endl;
			std::cerr << "Error: Maybe not supportted format" << std::endl;
			return false;
		}
		return true;
	}
}