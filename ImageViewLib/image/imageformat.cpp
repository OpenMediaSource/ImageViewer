#include <map>
#include <vector>
#include "imageformat.h"
#include "log.h"
namespace NsFormat
{
	std::map<std::string, ImgFormat> formatStringMap = {
		{"PNG", IMAGE_FORMAT_PNG},
		{"JPEG", IMAGE_FORMAT_JPEG},
		{"BMP", IMAGE_FORMAT_BMP},
		{"GIF", IMAGE_FORMAT_GIF},
		{"PPM", IMAGE_FORMAT_PPM},
		{"PGM", IMAGE_FORMAT_PGM},
		{"PBM", IMAGE_FORMAT_PBM},
		{"XBM", IMAGE_FORMAT_XBM},
		{"XPM", IMAGE_FORMAT_XPM},
		{"TIFF", IMAGE_FORMAT_TIFF},
		// YUV series
		/*
		YUV,AYUV,444P,YV24,YV32,Y410,Y416,YUY2
		VYUY,YVYU,P208,422H,Y210,Y216,YV16,P010
		P016,NV12,NV21,YV12,I420,I010,422V,NV11
		411P,411R
		*/
		{"YUV", IMAGE_FORMAT_YUV},
		{"AYUV", IMAGE_FORMAT_AYUV},
		{"444P", IMAGE_FORMAT_444P},
		{"YV24", IMAGE_FORMAT_YV24},
		{"YV32", IMAGE_FORMAT_YV32},
		{"Y410", IMAGE_FORMAT_Y410},
		{"Y416", IMAGE_FORMAT_Y416},
		{"YUY2", IMAGE_FORMAT_YUY2},
		{"VYUY", IMAGE_FORMAT_VYUY},
		{"YVYU", IMAGE_FORMAT_YVYU},
		{"P208", IMAGE_FORMAT_P208},
		{"422H", IMAGE_FORMAT_422H},
		{"Y210", IMAGE_FORMAT_Y210},
		{"Y216", IMAGE_FORMAT_Y216},
		{"YV16", IMAGE_FORMAT_YV16},
		{"P010", IMAGE_FORMAT_P010},
		{"P016", IMAGE_FORMAT_P016},
		{"NV12", IMAGE_FORMAT_NV12},
		{"NV21", IMAGE_FORMAT_NV21},
		{"YV12", IMAGE_FORMAT_YV12},
		{"I420", IMAGE_FORMAT_I420},
		{"I010", IMAGE_FORMAT_I010},
		{"422V", IMAGE_FORMAT_422V},
		{"NV11", IMAGE_FORMAT_NV11},
		{"411P", IMAGE_FORMAT_411P},
		{"411R", IMAGE_FORMAT_411R},

		// RGB series
		/*
		RGB24,RGBA,BGRA,ARGB,ABGR,RGBX,BGRX
		XRGB,XBGR,RGBP,BGRP,BGR565,RGB565
		ARGB64,ABGR64,AR30,AB30,A1RGB5,X1RGB5
		ARGB4,XRGB4
		*/
		{"RGB24", IMAGE_FORMAT_RGB24},
		{"BGR24", IMAGE_FORMAT_BGR24},
		{"RGBA", IMAGE_FORMAT_RGBA},
		{"BGRA", IMAGE_FORMAT_BGRA},
		{"ARGB", IMAGE_FORMAT_ARGB},
		{"ABGR", IMAGE_FORMAT_ABGR},
		{"RGBX", IMAGE_FORMAT_RGBX},
		{"BGRX", IMAGE_FORMAT_BGRX},
		{"XRGB", IMAGE_FORMAT_XRGB},
		{"XBGR", IMAGE_FORMAT_XBGR},
		{"RGBP", IMAGE_FORMAT_RGBP},
		{"BGRP", IMAGE_FORMAT_BGRP},
		{"BGR565", IMAGE_FORMAT_BGR565},
		{"RGB565", IMAGE_FORMAT_RGB565},
		{"ARGB64", IMAGE_FORMAT_ARGB64}, // A16B16G16R16
		{"ABGR64", IMAGE_FORMAT_ABGR64}, // X16B16G16R16
		{"AR30", IMAGE_FORMAT_AR30},     // A2R10G10B10
		{"AB30", IMAGE_FORMAT_AB30},     // A2B10G10R10
		{"A1RGB5", IMAGE_FORMAT_A1RGB5}, // A1B5G5R5
		{"X1RGB5", IMAGE_FORMAT_X1RGB5}, // X1B5G5R5
		{"ARGB4", IMAGE_FORMAT_ARGB4},   // A1B5G5R5
		{"XRGB4", IMAGE_FORMAT_XRGB4},   // X1B5G5R5
		// gray series
		/*
		Y16,Y8
		*/
		{"Y16", IMAGE_FORMAT_Y16},
		{"Y8", IMAGE_FORMAT_Y8},
		{"Y800", IMAGE_FORMAT_Y800},
		// RAW series
		/*
		Y16,Y8
		*/
		{"RAW8_RGGB", IMAGE_FORMAT_RAW8_RGGB},
		{"RAW8_GRBG", IMAGE_FORMAT_RAW8_GRBG},
		{"RAW8_BGGR", IMAGE_FORMAT_RAW8_BGGR},
		{"RAW8_GBRG", IMAGE_FORMAT_RAW8_GBRG},
		{"RAW10_RGGB", IMAGE_FORMAT_RAW10_RGGB},
		{"RAW10_GRBG", IMAGE_FORMAT_RAW10_GRBG},
		{"RAW10_BGGR", IMAGE_FORMAT_RAW10_BGGR},
		{"RAW10_GBRG", IMAGE_FORMAT_RAW10_GBRG},
		{"RAW12_RGGB", IMAGE_FORMAT_RAW12_RGGB},
		{"RAW12_GRBG", IMAGE_FORMAT_RAW12_GRBG},
		{"RAW12_BGGR", IMAGE_FORMAT_RAW12_BGGR},
		{"RAW12_GBRG", IMAGE_FORMAT_RAW12_GBRG},
		{"RAW16_RGGB", IMAGE_FORMAT_RAW16_RGGB},
		{"RAW16_GRBG", IMAGE_FORMAT_RAW16_GRBG},
		{"RAW16_BGGR", IMAGE_FORMAT_RAW16_BGGR},
		{"RAW16_GBRG", IMAGE_FORMAT_RAW16_GBRG}
	};

	// static ImageDesc formatDesc[]={
	//     {"PNG",IMAGE_FORMAT_PNG,0},
	//     {"JPEG",IMAGE_FORMAT_JPEG,0},
	//     {"BMP",IMAGE_FORMAT_BMP,0},

	//     //YUV series
	//     {"YUV",IMAGE_FORMAT_YUV,3},
	//     {"AYUV",IMAGE_FORMAT_AYUV,4},
	//     {"444P",IMAGE_FORMAT_444P,3},
	//     {"YV24",IMAGE_FORMAT_YV24,3},
	//     {"YV32",IMAGE_FORMAT_YV32,4},
	//     {"Y410",IMAGE_FORMAT_Y410,4},
	//     {"Y416",IMAGE_FORMAT_Y416,8},
	//     {"YUY2",IMAGE_FORMAT_YUY2,2},
	//     {"YUYV",IMAGE_FORMAT_YUY2,2},
	//     {"VYUY",IMAGE_FORMAT_VYUY,2},
	//     {"YVYU",IMAGE_FORMAT_YVYU,2},
	//     {"P208",IMAGE_FORMAT_P208,2},
	//     {"422H",IMAGE_FORMAT_422H,2},
	//     {"Y210",IMAGE_FORMAT_Y210,4},
	//     {"Y216",IMAGE_FORMAT_Y216,4},
	//     {"YV16",IMAGE_FORMAT_YV16,4},
	//     {"P010",IMAGE_FORMAT_P010,3},
	//     {"P016",IMAGE_FORMAT_P016,3},
	//     {"NV12",IMAGE_FORMAT_NV12,1.5},
	//     {"NV21",IMAGE_FORMAT_NV21,1.5},
	//     {"YV12(IMC3)",IMAGE_FORMAT_YV12,1.5},
	//     {"I420(IYUV)",IMAGE_FORMAT_I420,1.5},
	//     {"I010",IMAGE_FORMAT_I010,3},
	//     {"422V",IMAGE_FORMAT_422V,2},
	//     {"NV11",IMAGE_FORMAT_NV11,1.5},
	//     {"411P",IMAGE_FORMAT_411P,1.5},
	//     {"411R",IMAGE_FORMAT_411R,1.5},

	//     // RGB series
	//     {"RGB24",IMAGE_FORMAT_RGB24,3},
	//     {"RGBA",IMAGE_FORMAT_RGBA,4},
	//     {"BGRA",IMAGE_FORMAT_BGRA,4},
	//     {"ARGB",IMAGE_FORMAT_ARGB,4},
	//     {"ABGR",IMAGE_FORMAT_ABGR,4},
	//     {"RGBX",IMAGE_FORMAT_RGBX,4},
	//     {"BGRX",IMAGE_FORMAT_BGRX,4},
	//     {"XRGB",IMAGE_FORMAT_XRGB,4},
	//     {"XBGR",IMAGE_FORMAT_XBGR,4},
	//     {"RGBP",IMAGE_FORMAT_RGBP,3},
	//     {"BGRP",IMAGE_FORMAT_BGRP,3},
	//     {"BGR565",IMAGE_FORMAT_BGR565,2},
	//     {"RGB565",IMAGE_FORMAT_RGB565,2},
	//     {"ARGB64",IMAGE_FORMAT_ARGB64,8},
	//     {"ABGR64",IMAGE_FORMAT_ABGR64,8},
	//     {"AR30",IMAGE_FORMAT_AR30,4},
	//     {"AB30",IMAGE_FORMAT_AB30,4},
	//     {"A1RGB5",IMAGE_FORMAT_A1RGB5},//A1B5G5R5
	//     {"X1RGB5",IMAGE_FORMAT_X1RGB5},//X1B5G5R5
	//     //gray series
	//     {"Y16",IMAGE_FORMAT_Y16,2},
	//     {"Y8",IMAGE_FORMAT_Y8,1},
	//     {"Y800",IMAGE_FORMAT_Y800,1}
	// };
	std::vector<ImgFormat> querySupportFormats()
	{
		std::vector<ImgFormat> suppotedFmts;
		suppotedFmts.clear();
		std::map<std::string, ImgFormat>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			suppotedFmts.push_back(it->second);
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
		return (format > IMAGE_FORMAT_GRAY_MAX) && (format < IMAGE_FORMAT_RAW_MAX);
	}
	int mapStringToFormat(std::string value)
	{
		std::map<std::string, ImgFormat>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			if (!strcmp(it->first.c_str(), value.c_str()))
			{
				return it->second;
			}
		}
		return -1;
	}
	std::string mapFormatToString(int value)
	{
		std::map<std::string, ImgFormat>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			if (it->second == (ImgFormat)value)
			{
				return it->first;
			}
		}
		return "";
	}
	// #define TOSTR(enumCase) case enumCase: return #enumCase

	// const char *processTypeStr(ImageProcessType type)
	// {
	//     switch (type) {
	//     TOSTR(VAProfileNone);
	//     default: break;
	//     }
	//     return "<unknown profile>";
	// }
	unsigned int getImageBitsPerPix(int format)
	{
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
		case IMAGE_FORMAT_RAW8_RGGB:
		case IMAGE_FORMAT_RAW8_GBRG:
		case IMAGE_FORMAT_RAW8_BGGR:
		case IMAGE_FORMAT_RAW8_GRBG:
			bitsPerPix = 8;
			break;
		case IMAGE_FORMAT_RAW10_RGGB:
		case IMAGE_FORMAT_RAW10_GBRG:
		case IMAGE_FORMAT_RAW10_BGGR:
		case IMAGE_FORMAT_RAW10_GRBG:
		case IMAGE_FORMAT_RAW12_RGGB:
		case IMAGE_FORMAT_RAW12_GBRG:
		case IMAGE_FORMAT_RAW12_BGGR:
		case IMAGE_FORMAT_RAW12_GRBG:
		case IMAGE_FORMAT_RAW16_RGGB:
		case IMAGE_FORMAT_RAW16_GBRG:
		case IMAGE_FORMAT_RAW16_BGGR:
		case IMAGE_FORMAT_RAW16_GRBG:
			bitsPerPix = 16;
			break;
		default:
			LOGI("unkown format");
			break;
		}
		return bitsPerPix;
	}
#define ALIGN_UP(x, align) (((x) + (align) - 1) / (align) * (align))
	unsigned int getImageBitsPerPix(int format, int width, int alignemnt)
	{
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
		case IMAGE_FORMAT_RAW8_RGGB:
		case IMAGE_FORMAT_RAW8_GBRG:
		case IMAGE_FORMAT_RAW8_BGGR:
		case IMAGE_FORMAT_RAW8_GRBG:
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
		case IMAGE_FORMAT_RAW10_RGGB:
		case IMAGE_FORMAT_RAW10_GBRG:
		case IMAGE_FORMAT_RAW10_BGGR:
		case IMAGE_FORMAT_RAW10_GRBG:
		case IMAGE_FORMAT_RAW12_RGGB:
		case IMAGE_FORMAT_RAW12_GBRG:
		case IMAGE_FORMAT_RAW12_BGGR:
		case IMAGE_FORMAT_RAW12_GRBG:
		case IMAGE_FORMAT_RAW16_RGGB:
		case IMAGE_FORMAT_RAW16_GBRG:
		case IMAGE_FORMAT_RAW16_BGGR:
		case IMAGE_FORMAT_RAW16_GRBG:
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
	}
	unsigned int caculateImageSize(unsigned int width, unsigned int height, int format)
	{
		unsigned int size = 0;
		unsigned int bitsPerPix = getImageBitsPerPix(format);
		size = width * height * bitsPerPix;
		if (size % 8)
		{
			LOGI(" unsupport image size");
			return -1;
		}
		return size / 8;
	}
}