#include "imageio.h"
#include "imageutils.h"
#include "imageinfo.h"
#include "imageppm.h"
#include "imagetiff.h"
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
	}
	bool ImageReader::readData(unsigned char*& buffer) {
		unsigned char* img = NULL;
		if (desc == "ppm" || m_format == imageinfo::kFormatPpm ||
			desc == "pgm" || m_format == imageinfo::kFormatPgm ||
			desc == "pbm" || m_format == imageinfo::kFormatPbm)
		{
			int type = PPMType_FMT_P6;
			if (desc == "pgm" || m_format == imageinfo::kFormatPgm)
				type = PPMType_FMT_P5;
			else if (desc == "pgm" || m_format == imageinfo::kFormatPgm)
				type = PPMType_FMT_P4;
			PpmRead(m_fileName.c_str(), m_width, m_height, m_channels, type, img);
		}
		else
		{
			img = stbi_load(m_fileName.c_str(), &m_width, &m_height, &m_channels, 0);
			if (img == nullptr) {
				std::cerr << "Error: Failed to load image :" << m_fileName << std::endl;
				return false;
			}
		}
		if (m_shared_buf == nullptr)
		{
			m_shared_buf = std::make_shared<unsigned char>(img, [](char* p) {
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
			desc.compare("jpg") == 0 ||
			desc.compare("jpeg") == 0)
		{
#if 0
			ret = tje_encode_to_file_at_quality(filename.c_str(), 80, width, height, channels, data);
#else
			if (ret = stbi_write_jpg(filename.c_str(), width, height, channels, data, 80)) {
				std::cout << "Image saved successfully as 'output.jpg'" << std::endl;
			}
#endif
		}
		else if (subfix.compare("ppm") == 0 ||
			desc.compare("ppm") == 0)
		{
			PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P6, (unsigned char*)data);
		}
		else if (subfix.compare("pgm") == 0 ||
			desc.compare("pgm") == 0)
		{
			PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P5, (unsigned char*)data);
		}
		else if (subfix.compare("pbm") == 0 ||
			desc.compare("pbm") == 0)
		{
			PpmWrite(filename.c_str(), width, height, channels, PPMType_FMT_P4, (unsigned char*)data);
		}
		else if (subfix.compare("bmp") == 0 ||
			desc.compare("bmp") == 0)
		{
			ret = stbi_write_bmp(filename.c_str(), width, height, channels, data);
			if (!ret) {
				std::cout << "Image saved successfully as " << std::endl;
			}
		}
		else if (subfix.compare("tiff") == 0 ||
			desc.compare("tiff") == 0)
		{

		}
		else if (subfix.compare("png") == 0 ||
			desc.compare("png") == 0)
		{
			ret = stbi_write_png(filename.c_str(), width, height, channels, data, width * channels);
			if (!ret) {
				std::cout << "Image saved successfully as 'output.jpg'" << std::endl;
			}
		}
	}
}