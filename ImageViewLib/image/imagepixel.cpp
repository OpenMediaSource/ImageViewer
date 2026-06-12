#include <map>
#include "imagepixel.h"
#include "log.h"

extern int getRGBValueByFormat(unsigned char* src, unsigned int width, unsigned int height, NsPixel::PixValue& p_value, NsPixel::PixPos& p_pos, int format);
extern int setRGBValueByFormat(unsigned char* src, unsigned int width, unsigned int height, NsPixel::PixValue& p_value, NsPixel::PixPos& p_pos, int format);
extern int getYUVValueByFormat(unsigned char* src, unsigned int width, unsigned int height, NsPixel::PixValue& p_value, NsPixel::PixPos& p_pos, int format);
extern int setYUVValueByFormat(unsigned char* src, unsigned int width, unsigned int height, NsPixel::PixValue& p_value, NsPixel::PixPos& p_pos, int format);
extern int getRAWValueByFormat(unsigned char* src, unsigned int width, unsigned int height, NsPixel::PixValue& p_value, NsPixel::PixPos& p_pos, int format);
extern int setRAWValueByFormat(unsigned char* src, unsigned int width, unsigned int height, NsPixel::PixValue& p_value, NsPixel::PixPos& p_pos, int format);

namespace NsPixel
{
	using namespace NsFormat;
	int getPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height, PixValue& p_value, PixPos& p_pos, int format)
	{
		if (isRGBFormat((ImgFormat)format))
		{
			getRGBValueByFormat(src, width, height, p_value, p_pos, format);
		}
		else if (isYUVFormat((ImgFormat)format))
		{
			getYUVValueByFormat(src, width, height, p_value, p_pos, format);
		}
		else if (isRAWFormat((ImgFormat)format))
		{
			getRAWValueByFormat(src, width, height, p_value, p_pos, format);
		}
		else if (isGRAYFormat((ImgFormat)format))
		{
			unsigned int offset = p_pos.y * width + p_pos.x;
			if (format == IMAGE_FORMAT_Y16)
			{
				unsigned short value = reinterpret_cast<unsigned short*>(src)[offset];
				p_value.x = p_value.y = p_value.z = static_cast<unsigned char>(value >> 8);
			}
			else
			{
				p_value.x = p_value.y = p_value.z = src[offset];
			}
			p_value.a = 255;
		}
		else
		{
			LOGE("unkown format");
		}

		return 0;
	}
	int setPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height, PixValue& p_value, PixPos& p_pos, int format)
	{
		if (isRGBFormat((ImgFormat)format))
		{
			setRGBValueByFormat(src, width, height, p_value, p_pos, format);
		}
		else if (isYUVFormat((ImgFormat)format))
		{
			setYUVValueByFormat(src, width, height, p_value, p_pos, format);
		}
		else if (isRAWFormat((ImgFormat)format))
		{
			setRAWValueByFormat(src, width, height, p_value, p_pos, format);
		}
		else if (isGRAYFormat((ImgFormat)format))
		{
			unsigned int offset = p_pos.y * width + p_pos.x;
			if (format == IMAGE_FORMAT_Y16)
			{
				reinterpret_cast<unsigned short*>(src)[offset] = static_cast<unsigned short>(p_value.x) << 8;
			}
			else
			{
				src[offset] = p_value.x;
			}
		}
		else
		{
			LOGE("unkown format");
		}

		return 0;
	}
}