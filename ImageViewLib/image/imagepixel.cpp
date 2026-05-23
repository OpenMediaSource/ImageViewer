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
			LOGI("this is unimplemented");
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
			LOGI("this is unimplemented");
		}
		else
		{
			LOGE("unkown format");
		}

		return 0;
	}
}