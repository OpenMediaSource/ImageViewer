#include <map>
#include "imagepixel.h"
#include "log.h"

extern int GetRGBValueByFormat(unsigned char* src, unsigned int width, unsigned int height, Pixel::PixValue& value, Pixel::PixPos& pos, int format);
extern int SetRGBValueByFormat(unsigned char* src, unsigned int width, unsigned int height, Pixel::PixValue& value, Pixel::PixPos& pos, int format);
extern int GetYUVValueByFormat(unsigned char* src, unsigned int width, unsigned int height, Pixel::PixValue& value, Pixel::PixPos& pos, int format);
extern int SetYUVValueByFormat(unsigned char* src, unsigned int width, unsigned int height, Pixel::PixValue& value, Pixel::PixPos& pos, int format);
extern int GetRAWValueByFormat(unsigned char* src, unsigned int width, unsigned int height, Pixel::PixValue& value, Pixel::PixPos& pos, int format);
extern int SetRAWValueByFormat(unsigned char* src, unsigned int width, unsigned int height, Pixel::PixValue& value, Pixel::PixPos& pos, int format);

namespace Pixel
{
	using namespace Format;
	int GetPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height, PixValue& value, PixPos& pos, int format)
	{
		if (IsRGBFormat((ImgFormat)format))
		{
			GetRGBValueByFormat(src, width, height, value, pos, format);
		}
		else if (IsYUVFormat((ImgFormat)format))
		{
			GetYUVValueByFormat(src, width, height, value, pos, format);
		}
		else if (IsRAWFormat((ImgFormat)format))
		{
			GetRAWValueByFormat(src, width, height, value, pos, format);
		}
		else if (IsGRAYFormat((ImgFormat)format))
		{
			unsigned int offset = pos.y * width + pos.x;
			if (format == IMAGE_FORMAT_Y16)
			{
				unsigned short raw16 = reinterpret_cast<unsigned short*>(src)[offset];
				value.x = value.y = value.z = static_cast<unsigned char>(raw16 >> 8);
			}
			else
			{
				value.x = value.y = value.z = src[offset];
			}
			value.a = 255;
		}
		else
		{
			LOGE("unknown format");
		}

		return 0;
	}
	int SetPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height, PixValue& value, PixPos& pos, int format)
	{
		if (IsRGBFormat((ImgFormat)format))
		{
			SetRGBValueByFormat(src, width, height, value, pos, format);
		}
		else if (IsYUVFormat((ImgFormat)format))
		{
			SetYUVValueByFormat(src, width, height, value, pos, format);
		}
		else if (IsRAWFormat((ImgFormat)format))
		{
			SetRAWValueByFormat(src, width, height, value, pos, format);
		}
		else if (IsGRAYFormat((ImgFormat)format))
		{
			unsigned int offset = pos.y * width + pos.x;
			if (format == IMAGE_FORMAT_Y16)
			{
				reinterpret_cast<unsigned short*>(src)[offset] = static_cast<unsigned short>(value.x) << 8;
			}
			else
			{
				src[offset] = value.x;
			}
		}
		else
		{
			LOGE("unknown format");
		}

		return 0;
	}
}