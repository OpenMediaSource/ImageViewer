#include <map>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>
#include <cstdint>

#include "imageformat.h"
#include "log.h"
namespace NsFormat
{

	typedef struct _FormatDesCription
	{
		int format;
		int bits;
		int depth;
		int planes;
	}FormatDesCription;

	std::map<std::string, FormatDesCription> formatStringMap = {
		{"PNG", {IMAGE_FORMAT_PNG,-1,8,1}},
		{"JPEG", {IMAGE_FORMAT_JPEG,-1,8,1}},
		{"BMP", {IMAGE_FORMAT_BMP,-1,8,1}},
		{"GIF", {IMAGE_FORMAT_GIF,-1,8,1}},
		{"PPM", {IMAGE_FORMAT_PPM,-1,8,1}},
		{"PGM", {IMAGE_FORMAT_PGM,-1,8,1}},
		{"PBM", {IMAGE_FORMAT_PBM,-1,8,1}},
		{"XBM", {IMAGE_FORMAT_XBM,-1,8,1}},
		{"XPM", {IMAGE_FORMAT_XPM,-1,8,1}},
		{"TIFF", {IMAGE_FORMAT_TIFF,-1,8,1}},
		{"WEBP", {IMAGE_FORMAT_WEBP,-1,8,1}},
		{"HEIF", {IMAGE_FORMAT_HEIF,-1,8,1}},
		{"AVIF", {IMAGE_FORMAT_AVIF,-1,8,1}},
		{"RAW", {IMAGE_FORMAT_RAW,-1,8,1}},
		// YUV series
		/*
		YUV,AYUV,444P,YV24,YV32,Y410,Y416,YUY2
		VYUY,YVYU,P208,422H,Y210,Y216,YV16,P010
		P016,NV12,NV21,YV12,I420,I010,422V,NV11
		411P,411R
		*/
		{"YUV", {IMAGE_FORMAT_YUV,24,8,1}},
		{"AYUV", {IMAGE_FORMAT_AYUV,32,8,1}},
		{"444P", {IMAGE_FORMAT_444P,24,8,3}},
		{"YV24", {IMAGE_FORMAT_YV24,24,8,3}},
		{"YV32", {IMAGE_FORMAT_YV32,32,8,4}},
		{"Y410", {IMAGE_FORMAT_Y410,32,8,1}},
		{"Y416", {IMAGE_FORMAT_Y416,64,8,1}},
		{"YUY2", {IMAGE_FORMAT_YUY2,16,8,1}},
		{"VYUY", {IMAGE_FORMAT_VYUY,16,8,1}},
		{"YVYU", {IMAGE_FORMAT_YVYU,16,8,1}},
		{"P208", {IMAGE_FORMAT_P208,16,8,2}},
		{"422H", {IMAGE_FORMAT_422H,24,8,3}},
		{"Y210", {IMAGE_FORMAT_Y210,24,8,1}},
		{"Y216", {IMAGE_FORMAT_Y216,24,8,1}},
		{"YV16", {IMAGE_FORMAT_YV16,24,8,3}},
		{"NV16", {IMAGE_FORMAT_NV16,16,8,2}},
		{"NV61", {IMAGE_FORMAT_NV61,16,8,2}},
		{"P010", {IMAGE_FORMAT_P010,24,8,2}},
		{"P016", {IMAGE_FORMAT_P016,24,8,2}},
		{"NV12", {IMAGE_FORMAT_NV12,12,8,2}},
		{"NV21", {IMAGE_FORMAT_NV21,12,8,2}},
		{"YV12", {IMAGE_FORMAT_YV12,12,8,3}},
		{"I420", {IMAGE_FORMAT_I420,12,8,3}},
		{"I010", {IMAGE_FORMAT_I010,24,8,3}},
		{"422V", {IMAGE_FORMAT_422V,16,8,3}},
		{"NV11", {IMAGE_FORMAT_NV11,12,8,2}},
		{"411P", {IMAGE_FORMAT_411P,12,8,3}},
		{"411R", {IMAGE_FORMAT_411R,12,8,3}},
		{"AI44", {IMAGE_FORMAT_AI44,8,8,3}},

		// RGB series
		/*
		RGB24,RGBA,BGRA,ARGB,ABGR,RGBX,BGRX
		XRGB,XBGR,RGBP,BGRP,BGR565,RGB565
		ARGB64,ABGR64,AR30,AB30,A1RGB5,X1RGB5
		ARGB4,XRGB4
		*/
		{"RGB24", {IMAGE_FORMAT_RGB24,24,8,1}},
		{"BGR24", {IMAGE_FORMAT_BGR24,24,8,1}},
		{"RGBA", {IMAGE_FORMAT_RGBA,32,8,1}},
		{"BGRA", {IMAGE_FORMAT_BGRA,32,8,1}},
		{"ARGB", {IMAGE_FORMAT_ARGB,32,8,1}},
		{"ABGR", {IMAGE_FORMAT_ABGR,32,8,1}},
		{"RGBX", {IMAGE_FORMAT_RGBX,32,8,1}},
		{"BGRX", {IMAGE_FORMAT_BGRX,32,8,1}},
		{"XRGB", {IMAGE_FORMAT_XRGB,32,8,1}},
		{"XBGR", {IMAGE_FORMAT_XBGR,32,8,1}},
		{"RGBP", {IMAGE_FORMAT_RGBP,24,8,3}},
		{"BGRP", {IMAGE_FORMAT_BGRP,24,8,3}},
		{"BGR565", {IMAGE_FORMAT_BGR565,16,8,1}},
		{"RGB565", {IMAGE_FORMAT_RGB565,16,8,1}},
		{"ARGB64", {IMAGE_FORMAT_ARGB64,64,8,1}}, // A16B16G16R16
		{"ABGR64", {IMAGE_FORMAT_ABGR64,64,8,1}}, // X16B16G16R16
		{"AR30", {IMAGE_FORMAT_AR30,32,8,1}},     // A2R10G10B10
		{"AB30", {IMAGE_FORMAT_AB30,32,8,1}},     // A2B10G10R10
		{"A1RGB5", {IMAGE_FORMAT_A1RGB5,16,4,1}}, // A1B5G5R5
		{"X1RGB5", {IMAGE_FORMAT_X1RGB5,16,4,1}}, // X1B5G5R5
		{"ARGB4", {IMAGE_FORMAT_ARGB4,16,4,1}},   // A1B5G5R5
		{"XRGB4", {IMAGE_FORMAT_XRGB4,16,4,1}},   // X1B5G5R5
		// gray series
		/*
		Y16,Y8
		*/
		{"Y16", {IMAGE_FORMAT_Y16,16,16,1}},
		{"Y8", {IMAGE_FORMAT_Y8,8,8,1}},
		{"Y800", {IMAGE_FORMAT_Y800,8,8,1}},
		// BAYER series
		/*
		Y16,Y8
		*/
		{"BAYER8_RGGB", {IMAGE_FORMAT_BAYER8_RGGB,8,8,1}},
		{"BAYER8_GRBG", {IMAGE_FORMAT_BAYER8_GRBG,8,8,1}},
		{"BAYER8_BGGR", {IMAGE_FORMAT_BAYER8_BGGR,8,8,1}},
		{"BAYER8_GBRG", {IMAGE_FORMAT_BAYER8_GBRG,8,8,1}},
		{"BAYER10_RGGB", {IMAGE_FORMAT_BAYER10_RGGB,16,10,1}},
		{"BAYER10_GRBG", {IMAGE_FORMAT_BAYER10_GRBG,16,10,1}},
		{"BAYER10_BGGR", {IMAGE_FORMAT_BAYER10_BGGR,16,10,1}},
		{"BAYER10_GBRG", {IMAGE_FORMAT_BAYER10_GBRG,16,10,1}},
		{"BAYER12_RGGB", {IMAGE_FORMAT_BAYER12_RGGB,16,12,1}},
		{"BAYER12_GRBG", {IMAGE_FORMAT_BAYER12_GRBG,16,12,1}},
		{"BAYER12_BGGR", {IMAGE_FORMAT_BAYER12_BGGR,16,12,1}},
		{"BAYER12_GBRG", {IMAGE_FORMAT_BAYER12_GBRG,16,12,1}},
		{"BAYER16_RGGB", {IMAGE_FORMAT_BAYER16_RGGB,16,16,1}},
		{"BAYER16_GRBG", {IMAGE_FORMAT_BAYER16_GRBG,16,16,1}},
		{"BAYER16_BGGR", {IMAGE_FORMAT_BAYER16_BGGR,16,16,1}},
		{"BAYER16_GBRG", {IMAGE_FORMAT_BAYER16_GBRG,16,16,1}}
	};



	static inline bool iequals(const std::string& a, const std::string& b) {
		if (a.size() != b.size()) return false;
		std::string a_lower = a;
		std::string b_lower = b;
		std::transform(a_lower.begin(), a_lower.end(), a_lower.begin(), ::tolower);
		std::transform(b_lower.begin(), b_lower.end(), b_lower.begin(), ::tolower);
		return a_lower == b_lower;
	}

	std::vector<int> querySupportFormats()
	{
		std::vector<int> suppotedFmts;
		suppotedFmts.clear();
		std::map<std::string, FormatDesCription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDesCription des = it->second;
			suppotedFmts.push_back(des.format);
		}
		return suppotedFmts;
	}
	bool isNormalFormat(int format)
	{
		return (format >= IMAGE_FORMAT_NONE) && (format <= IMAGE_FORMAT_NORMAL_MAX);
	}
	bool isYUVFormat(int format)
	{
		return (format > IMAGE_FORMAT_NORMAL_MAX) && (format < IMAGE_FORMAT_YUV_MAX);
	}
	bool isRGBFormat(int format)
	{
		return (format > IMAGE_FORMAT_YUV_MAX) && (format < IMAGE_FORMAT_RGB_MAX);
	}
	bool isGRAYFormat(int format)
	{
		return (format > IMAGE_FORMAT_RGB_MAX) && (format < IMAGE_FORMAT_GRAY_MAX);
	}
	bool isRAWFormat(int format)
	{
		return (format > IMAGE_FORMAT_GRAY_MAX) && (format < IMAGE_FORMAT_BAYER_MAX);
	}
	int mapStringToFormat(std::string value)
	{
		std::map<std::string, FormatDesCription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			if (iequals(it->first, value))
			{
				FormatDesCription des = it->second;

				return des.format;
			}
		}
		return -1;
	}
	std::string mapFormatToString(int value)
	{
		std::map<std::string, FormatDesCription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDesCription des = it->second;
			if (des.format == value)
			{
				return it->first;
			}
		}
		return "";
	}
	unsigned int getImageDepth(int format)
	{
		std::map<std::string, FormatDesCription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDesCription des = it->second;
			if (des.format == format)
			{
				return des.depth;
			}
		}
		LOGI("unkown format");
		return 0;
	}
	unsigned int getImageBitsPerPix(int format)
	{
		std::map<std::string, FormatDesCription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDesCription des = it->second;
			if (des.format == format)
			{
				if (des.bits <= 0)
				{
					LOGI("format has no fixed bits-per-pixel");
					return 0;
				}
				return des.bits;
			}
		}
		LOGI("unkown format");
		return 0;
#if 0
		unsigned int bitsPerPix = 0;
		switch (format)
		{
			// YUV444 series
		case IMAGE_FORMAT_YUV:
		case IMAGE_FORMAT_444P:
		case IMAGE_FORMAT_YV24:
			bitsPerPix = 24;
			break;
		case IMAGE_FORMAT_AYUV:
		case IMAGE_FORMAT_YV32:
		case IMAGE_FORMAT_Y410:
			bitsPerPix = 32;
			break;
		case IMAGE_FORMAT_Y416:
			bitsPerPix = 64;
			break;
		case IMAGE_FORMAT_YUY2:
		case IMAGE_FORMAT_VYUY:
		case IMAGE_FORMAT_YVYU:
		case IMAGE_FORMAT_P208:
		case IMAGE_FORMAT_422H:
		case IMAGE_FORMAT_Y210:
		case IMAGE_FORMAT_YV16:
			bitsPerPix = 16;
			break;
		case IMAGE_FORMAT_Y216:
			bitsPerPix = 64;
			break;
		case IMAGE_FORMAT_P010:
		case IMAGE_FORMAT_P016:
			bitsPerPix = 24;
			break;
		case IMAGE_FORMAT_NV12:
		case IMAGE_FORMAT_NV21:
		case IMAGE_FORMAT_YV12:
		case IMAGE_FORMAT_I420:
			bitsPerPix = 12;
			break;
		case IMAGE_FORMAT_I010:
			bitsPerPix = 24;
			break;
		case IMAGE_FORMAT_422V:
			bitsPerPix = 16;
			break;
		case IMAGE_FORMAT_NV11:
		case IMAGE_FORMAT_411P:
		case IMAGE_FORMAT_411R:
			bitsPerPix = 12;
			break;
		case IMAGE_FORMAT_RGBA:
		case IMAGE_FORMAT_BGRA:
		case IMAGE_FORMAT_ARGB:
		case IMAGE_FORMAT_ABGR:
		case IMAGE_FORMAT_RGBX:
		case IMAGE_FORMAT_BGRX:
		case IMAGE_FORMAT_XRGB:
		case IMAGE_FORMAT_XBGR:
		case IMAGE_FORMAT_AR30:
		case IMAGE_FORMAT_AB30:
			bitsPerPix = 32;
			break;
		case IMAGE_FORMAT_RGBP:
		case IMAGE_FORMAT_BGRP:
		case IMAGE_FORMAT_RGB24:
		case IMAGE_FORMAT_BGR24:
			bitsPerPix = 24;
			break;
		case IMAGE_FORMAT_BGR565:
		case IMAGE_FORMAT_RGB565:
		case IMAGE_FORMAT_ARGB4:
		case IMAGE_FORMAT_XRGB4:
		case IMAGE_FORMAT_X1RGB5:
		case IMAGE_FORMAT_A1RGB5:
			bitsPerPix = 16;
			break;
		case IMAGE_FORMAT_ARGB64:
		case IMAGE_FORMAT_ABGR64:
			bitsPerPix = 64;
			break;
		case IMAGE_FORMAT_Y8:
		case IMAGE_FORMAT_Y800:
			bitsPerPix = 8;
			break;
		case IMAGE_FORMAT_Y16:
			bitsPerPix = 16;
			break;
		case IMAGE_FORMAT_AI44:
			bitsPerPix = 8;
			break;
		case IMAGE_FORMAT_BAYER8_RGGB:
		case IMAGE_FORMAT_BAYER8_GBRG:
		case IMAGE_FORMAT_BAYER8_BGGR:
		case IMAGE_FORMAT_BAYER8_GRBG:
			bitsPerPix = 8;
			break;
		case IMAGE_FORMAT_BAYER10_RGGB:
		case IMAGE_FORMAT_BAYER10_GBRG:
		case IMAGE_FORMAT_BAYER10_BGGR:
		case IMAGE_FORMAT_BAYER10_GRBG:
		case IMAGE_FORMAT_BAYER12_RGGB:
		case IMAGE_FORMAT_BAYER12_GBRG:
		case IMAGE_FORMAT_BAYER12_BGGR:
		case IMAGE_FORMAT_BAYER12_GRBG:
		case IMAGE_FORMAT_BAYER16_RGGB:
		case IMAGE_FORMAT_BAYER16_GBRG:
		case IMAGE_FORMAT_BAYER16_BGGR:
		case IMAGE_FORMAT_BAYER16_GRBG:
			bitsPerPix = 16;
			break;
		default:
			LOGI("unkown format");
			break;
		}
		return bitsPerPix;
#endif
	}
#define ALIGN_UP(x, align) (((x) + (align) - 1) / (align) * (align))
	unsigned int getImageStride(int format, int width, int alignemnt)
	{
		std::map<std::string, FormatDesCription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDesCription des = it->second;
			if (des.format == format)
			{
				int bits = getImageBitsPerPix(format);
				return ALIGN_UP(width * bits / 8, alignemnt);
			}
		}
		LOGI("unkown format");
		return 0;
#if 0
		unsigned int	stride = ALIGN_UP(width, alignemnt);
		switch (format)
		{
			// YUV444 series
		case IMAGE_FORMAT_YUV:
		case IMAGE_FORMAT_RGB24:
		case IMAGE_FORMAT_BGR24:
			stride = ALIGN_UP(width * 3, alignemnt);
			break;
		case IMAGE_FORMAT_AYUV:
			stride = ALIGN_UP(width * 4, alignemnt);
			break;
		case IMAGE_FORMAT_P208:
		case IMAGE_FORMAT_422H:
		case IMAGE_FORMAT_Y210:
		case IMAGE_FORMAT_YV16:
		case IMAGE_FORMAT_YV32:
		case IMAGE_FORMAT_Y410:
		case IMAGE_FORMAT_Y416:
		case IMAGE_FORMAT_444P:
		case IMAGE_FORMAT_YV24:
		case IMAGE_FORMAT_Y216:
		case IMAGE_FORMAT_NV12:
		case IMAGE_FORMAT_NV21:
		case IMAGE_FORMAT_YV12:
		case IMAGE_FORMAT_I420:
		case IMAGE_FORMAT_422V:
		case IMAGE_FORMAT_NV11:
		case IMAGE_FORMAT_411P:
		case IMAGE_FORMAT_411R:
		case IMAGE_FORMAT_RGBP:
		case IMAGE_FORMAT_BGRP:
		case IMAGE_FORMAT_Y8:
		case IMAGE_FORMAT_Y800:
		case IMAGE_FORMAT_BAYER8_RGGB:
		case IMAGE_FORMAT_BAYER8_GBRG:
		case IMAGE_FORMAT_BAYER8_BGGR:
		case IMAGE_FORMAT_BAYER8_GRBG:
		case IMAGE_FORMAT_AI44:
			stride = ALIGN_UP(width, alignemnt);
			break;
		case IMAGE_FORMAT_YUY2:
		case IMAGE_FORMAT_VYUY:
		case IMAGE_FORMAT_YVYU:
		case IMAGE_FORMAT_P010:
		case IMAGE_FORMAT_P016:
		case IMAGE_FORMAT_I010:
		case IMAGE_FORMAT_BGR565:
		case IMAGE_FORMAT_RGB565:
		case IMAGE_FORMAT_ARGB4:
		case IMAGE_FORMAT_XRGB4:
		case IMAGE_FORMAT_X1RGB5:
		case IMAGE_FORMAT_A1RGB5:
		case IMAGE_FORMAT_Y16:
		case IMAGE_FORMAT_BAYER10_RGGB:
		case IMAGE_FORMAT_BAYER10_GBRG:
		case IMAGE_FORMAT_BAYER10_BGGR:
		case IMAGE_FORMAT_BAYER10_GRBG:
		case IMAGE_FORMAT_BAYER12_RGGB:
		case IMAGE_FORMAT_BAYER12_GBRG:
		case IMAGE_FORMAT_BAYER12_BGGR:
		case IMAGE_FORMAT_BAYER12_GRBG:
		case IMAGE_FORMAT_BAYER16_RGGB:
		case IMAGE_FORMAT_BAYER16_GBRG:
		case IMAGE_FORMAT_BAYER16_BGGR:
		case IMAGE_FORMAT_BAYER16_GRBG:
			stride = ALIGN_UP(width * 2, alignemnt);
			break;
		case IMAGE_FORMAT_RGBA:
		case IMAGE_FORMAT_BGRA:
		case IMAGE_FORMAT_ARGB:
		case IMAGE_FORMAT_ABGR:
		case IMAGE_FORMAT_RGBX:
		case IMAGE_FORMAT_BGRX:
		case IMAGE_FORMAT_XRGB:
		case IMAGE_FORMAT_XBGR:
		case IMAGE_FORMAT_AR30:
		case IMAGE_FORMAT_AB30:
			stride = ALIGN_UP(width * 4, alignemnt);
			break;
		case IMAGE_FORMAT_ARGB64:
		case IMAGE_FORMAT_ABGR64:
			stride = ALIGN_UP(width * 8, alignemnt);
			break;
		default:
			LOGI("unkown format");
			break;
		}
		return stride;
#endif
	}
	unsigned int caculateImageSize(unsigned int width, unsigned int height, int format)
	{
		unsigned int bitsPerPix = getImageBitsPerPix(format);
		if (bitsPerPix == 0)
		{
			LOGI(" unsupport image size");
			return 0;
		}
		uint64_t totalBits = (uint64_t)width * (uint64_t)height * (uint64_t)bitsPerPix;
		if (totalBits % 8)
		{
			LOGI(" unsupport image size");
			return 0;
		}
		uint64_t totalBytes = totalBits / 8;
		if (totalBytes > (uint64_t)UINT32_MAX)
		{
			LOGI(" image size overflow");
			return 0;
		}
		return (unsigned int)totalBytes;
	}
}