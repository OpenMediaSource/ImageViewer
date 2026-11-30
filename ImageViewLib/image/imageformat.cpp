#include <map>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>
#include <cstdint>

#include "imageformat.h"
#include "log.h"
namespace Format
{

	struct FormatDescription
	{
		int format;
		int bits;
		int depth;
		int planes;
		std::vector<std::string> extensions;
		// Default: readable and writable. Overridden per entry below for
		// decode-only formats and for optional codecs that may be absent.
		unsigned int caps = FORMAT_CAP_READ | FORMAT_CAP_WRITE;
	};

	// Capability shortcuts for codecs gated at build time. The HAS_* macros
	// reach this translation unit through the ImageView target's link
	// interface (see ImageViewLib/CMakeLists.txt).
#ifdef HAS_LIBWEBP
#define CAP_WEBP (FORMAT_CAP_READ | FORMAT_CAP_WRITE)
#else
#define CAP_WEBP (FORMAT_CAP_NONE)
#endif
#ifdef HAS_LIBHEIF
#define CAP_HEIF_READ (FORMAT_CAP_READ)
#else
#define CAP_HEIF_READ (FORMAT_CAP_NONE)
#endif
// HEIC writing needs an HEVC encoder; the bundled libheif only decodes HEVC.
// The 10/12-bit variants are separate format values (HEIF_10/12, AVIF_10/12).
#define CAP_HEIF (CAP_HEIF_READ)
#if defined(HAS_LIBHEIF) && defined(HAS_AVIF_ENCODER)
#define CAP_AVIF (CAP_HEIF_READ | FORMAT_CAP_WRITE)
#else
#define CAP_AVIF (CAP_HEIF_READ)
#endif
#ifdef HAS_LIBRAW
#define CAP_RAW (FORMAT_CAP_READ)
#else
#define CAP_RAW (FORMAT_CAP_NONE)
#endif

	std::map<std::string, FormatDescription> formatStringMap = {
		{"PNG", {IMAGE_FORMAT_PNG,-1,8,1, {"png"}}},
		{"JPEG", {IMAGE_FORMAT_JPEG,-1,8,1, {"jpg", "jpeg", "jpe", "jfif"}}},
		{"BMP", {IMAGE_FORMAT_BMP,-1,8,1, {"bmp", "dib"}}},
		{"GIF", {IMAGE_FORMAT_GIF,-1,8,1, {"gif"}}},
		{"PPM", {IMAGE_FORMAT_PPM,-1,8,1, {"ppm"}}},
		{"PGM", {IMAGE_FORMAT_PGM,-1,8,1, {"pgm"}}},
		{"PBM", {IMAGE_FORMAT_PBM,-1,8,1, {"pbm"}}},
		{"XBM", {IMAGE_FORMAT_XBM,-1,8,1, {"xbm"}}},
		{"XPM", {IMAGE_FORMAT_XPM,-1,8,1, {"xpm"}}},
		{"TIFF", {IMAGE_FORMAT_TIFF,-1,8,1, {"tif", "tiff"}}},
		{"WEBP", {IMAGE_FORMAT_WEBP,-1,8,1, {"webp"}, CAP_WEBP}},
		{"HEIF", {IMAGE_FORMAT_HEIF,-1,8,1, {"heif", "heic", "hif"}, CAP_HEIF}},
		{"AVIF", {IMAGE_FORMAT_AVIF,-1,8,1, {"avif"}, CAP_AVIF}},
		// High-bit-depth variants share the container extensions but carry an
		// explicit sample depth. HEIF (HEVC) remains decode-only; AVIF can be
		// written at 10/12-bit when the AV1 encoder is available.
		{"HEIF_10", {IMAGE_FORMAT_HEIF_10,-1,10,1, {"heif", "heic", "hif"}, CAP_HEIF}},
		{"HEIF_12", {IMAGE_FORMAT_HEIF_12,-1,12,1, {"heif", "heic", "hif"}, CAP_HEIF}},
		{"AVIF_10", {IMAGE_FORMAT_AVIF_10,-1,10,1, {"avif"}, CAP_AVIF}},
		{"AVIF_12", {IMAGE_FORMAT_AVIF_12,-1,12,1, {"avif"}, CAP_AVIF}},
		{"RAW", {IMAGE_FORMAT_RAW,-1,8,1, {"raw", "arw", "cr2", "cr3", "dng", "nef", "orf", "rw2", "srw", "pef", "raf", "crw"}, CAP_RAW}},
		{"QOI", {IMAGE_FORMAT_QOI,-1,8,1, {"qoi"}, FORMAT_CAP_READ | FORMAT_CAP_WRITE}},
		{"ICO", {IMAGE_FORMAT_ICO,-1,8,1, {"ico", "cur"}, FORMAT_CAP_READ}},
		{"ICNS", {IMAGE_FORMAT_ICNS,-1,8,1, {"icns"}, FORMAT_CAP_READ}},
		{"DDS", {IMAGE_FORMAT_DDS,-1,8,1, {"dds"}, FORMAT_CAP_READ}},
		{"KTX", {IMAGE_FORMAT_KTX,-1,8,1, {"ktx"}, FORMAT_CAP_READ}},
		// Radiance RGBE; stb decodes to 8-bit LDR RGB (no writer branch yet).
		{"HDR", {IMAGE_FORMAT_HDR,-1,8,1, {"hdr"}, FORMAT_CAP_READ}},
		// XML vector graphics, rasterized by nanosvg at decode time.
		{"SVG", {IMAGE_FORMAT_SVG,-1,8,1, {"svg"}, FORMAT_CAP_READ}},
		{"TGA", {IMAGE_FORMAT_TGA,-1,8,1, {"tga"}}},
		// Photoshop composite view only; layers/masks are not preserved.
		{"PSD", {IMAGE_FORMAT_PSD,-1,8,1, {"psd"}, FORMAT_CAP_READ}},
		// YUV series
		/*
		YUV,AYUV,444P,YV24,YV32,Y410,Y416,YUY2
		VYUY,YVYU,P208,422H,Y210,Y216,YV16,P010
		P016,NV12,NV21,YV12,I420,I010,422V,NV11
		411P,411R
		*/
		{"YUV", {IMAGE_FORMAT_YUV,24,8,1, {"yuv"}}},
		{"AYUV", {IMAGE_FORMAT_AYUV,32,8,1, {"ayuv", "yuv"}}},
		{"444P", {IMAGE_FORMAT_444P,24,8,3, {"444p", "yuv"}}},
		{"YV24", {IMAGE_FORMAT_YV24,24,8,3, {"yv24", "yuv"}}},
		{"YV32", {IMAGE_FORMAT_YV32,32,8,4, {"yv32", "yuv"}}},
		{"Y410", {IMAGE_FORMAT_Y410,32,8,1, {"y410", "yuv"}}},
		{"Y416", {IMAGE_FORMAT_Y416,64,8,1, {"y416", "yuv"}}},
		{"YUY2", {IMAGE_FORMAT_YUY2,16,8,1, {"yuyv", "yuy2", "yuv"}}},
		{"VYUY", {IMAGE_FORMAT_VYUY,16,8,1, {"vyuy", "yuv"}}},
		{"YVYU", {IMAGE_FORMAT_YVYU,16,8,1, {"yvyu", "yuv"}}},
		{"P208", {IMAGE_FORMAT_P208,16,8,2, {"p208", "yuv"}}},
		{"422H", {IMAGE_FORMAT_422H,24,8,3, {"422h", "yuv"}}},
		{"Y210", {IMAGE_FORMAT_Y210,24,8,1, {"y210", "yuv"}}},
		{"Y216", {IMAGE_FORMAT_Y216,24,8,1, {"y216", "yuv"}}},
		{"YV16", {IMAGE_FORMAT_YV16,24,8,3, {"yv16", "yuv"}}},
		{"NV16", {IMAGE_FORMAT_NV16,16,8,2, {"nv16", "yuv"}}},
		{"NV61", {IMAGE_FORMAT_NV61,16,8,2, {"nv61", "yuv"}}},
		{"P010", {IMAGE_FORMAT_P010,24,8,2, {"p010", "yuv"}}},
		{"P016", {IMAGE_FORMAT_P016,24,8,2, {"p016", "yuv"}}},
		{"NV12", {IMAGE_FORMAT_NV12,12,8,2, {"nv12", "yuv"}}},
		{"NV21", {IMAGE_FORMAT_NV21,12,8,2, {"nv21", "yuv"}}},
		{"YV12", {IMAGE_FORMAT_YV12,12,8,3, {"yv12", "yuv"}}},
		{"I420", {IMAGE_FORMAT_I420,12,8,3, {"i420", "yuv"}}},
		{"I010", {IMAGE_FORMAT_I010,24,8,3, {"i010", "yuv"}}},
		{"422V", {IMAGE_FORMAT_422V,16,8,3, {"422v", "yuv"}}},
		{"NV11", {IMAGE_FORMAT_NV11,12,8,2, {"nv11", "yuv"}}},
		{"411P", {IMAGE_FORMAT_411P,12,8,3, {"411p", "yuv"}}},
		{"411R", {IMAGE_FORMAT_411R,12,8,3, {"411r", "yuv"}}},
		{"NV12_TILED4x2", {IMAGE_FORMAT_NV12_TILED4x2,12,8,2, {"nv12t4x2", "yuv"}}},
		{"NV12_TILED8x4", {IMAGE_FORMAT_NV12_TILED8x4,12,8,2, {"nv12t8x4", "yuv"}}},
		{"NV12_TILED16x8", {IMAGE_FORMAT_NV12_TILED16x8,12,8,2, {"nv12t16x8", "yuv"}}},
		{"NV12_TILED32x16", {IMAGE_FORMAT_NV12_TILED32x16,12,8,2, {"nv12t32x16", "yuv"}}},
		{"NV12_TILED64x32", {IMAGE_FORMAT_NV12_TILED64x32,12,8,2, {"nv12t64x32", "yuv"}}},
		{"NV12_TILED128x64", {IMAGE_FORMAT_NV12_TILED128x64,12,8,2, {"nv12t128x64", "yuv"}}},
		{"NV12_TILED2x2", {IMAGE_FORMAT_NV12_TILED2x2,12,8,2, {"nv12t2x2", "yuv"}}},
		{"NV12_TILED4x4", {IMAGE_FORMAT_NV12_TILED4x4,12,8,2, {"nv12t4x4", "yuv"}}},
		{"NV12_TILED8x8", {IMAGE_FORMAT_NV12_TILED8x8,12,8,2, {"nv12t8x8", "yuv"}}},
		{"NV12_TILED16x16", {IMAGE_FORMAT_NV12_TILED16x16,12,8,2, {"nv12t16x16", "yuv"}}},
		{"NV12_TILED32x32", {IMAGE_FORMAT_NV12_TILED32x32,12,8,2, {"nv12t32x32", "yuv"}}},
		{"NV12_TILED64x64", {IMAGE_FORMAT_NV12_TILED64x64,12,8,2, {"nv12t64x64", "yuv"}}},
		{"NV12_TILED128x128", {IMAGE_FORMAT_NV12_TILED128x128,12,8,2, {"nv12t128x128", "yuv"}}},
		{"AI44", {IMAGE_FORMAT_AI44,8,8,3, {"ai44", "yuv"}}},

		// RGB series
		/*
		RGB24,RGBA,BGRA,ARGB,ABGR,RGBX,BGRX
		XRGB,XBGR,RGBP,BGRP,BGR565,RGB565
		ARGB64,ABGR64,AR30,AB30,A1RGB5,X1RGB5
		ARGB4,XRGB4
		*/
		{"RGB24", {IMAGE_FORMAT_RGB24,24,8,1, {"rgb"}}},
		{"BGR24", {IMAGE_FORMAT_BGR24,24,8,1, {"bgr", "rgb"}}},
		{"RGBA", {IMAGE_FORMAT_RGBA,32,8,1, {"rgba", "rgb"}}},
		{"BGRA", {IMAGE_FORMAT_BGRA,32,8,1, {"bgra", "rgb"}}},
		{"ARGB", {IMAGE_FORMAT_ARGB,32,8,1, {"argb", "rgb"}}},
		{"ABGR", {IMAGE_FORMAT_ABGR,32,8,1, {"abgr", "rgb"}}},
		{"RGBX", {IMAGE_FORMAT_RGBX,32,8,1, {"rgbx", "rgb"}}},
		{"BGRX", {IMAGE_FORMAT_BGRX,32,8,1, {"bgrx", "rgb"}}},
		{"XRGB", {IMAGE_FORMAT_XRGB,32,8,1, {"xrgb", "rgb"}}},
		{"XBGR", {IMAGE_FORMAT_XBGR,32,8,1, {"xbgr", "rgb"}}},
		{"RGBP", {IMAGE_FORMAT_RGBP,24,8,3, {"rgbp", "rgb"}}},
		{"BGRP", {IMAGE_FORMAT_BGRP,24,8,3, {"bgrp", "bgr", "rgb"}}},
		{"BGR565", {IMAGE_FORMAT_BGR565,16,8,1, {"bgr565", "rgb"}}},
		{"RGB565", {IMAGE_FORMAT_RGB565,16,8,1, {"rgb565", "rgb"}}},
		{"ARGB64", {IMAGE_FORMAT_ARGB64,64,8,1, {"argb64", "rgb"}}}, // A16B16G16R16
		{"ABGR64", {IMAGE_FORMAT_ABGR64,64,8,1, {"abgr64", "rgb"}}}, // X16B16G16R16
		{"AR30", {IMAGE_FORMAT_AR30,32,8,1, {"ar30", "rgb"}}},     // A2R10G10B10
		{"AB30", {IMAGE_FORMAT_AB30,32,8,1, {"ab30", "rgb"}}},     // A2B10G10R10
		{"A1RGB5", {IMAGE_FORMAT_A1RGB5,16,4,1, {"a1rgb5", "rgb"}}}, // A1B5G5R5
		{"X1RGB5", {IMAGE_FORMAT_X1RGB5,16,4,1, {"x1rgb5", "rgb"}}}, // X1B5G5R5
		{"ARGB4", {IMAGE_FORMAT_ARGB4,16,4,1, {"argb4", "rgb"}}},   // A1B5G5R5
		{"XRGB4", {IMAGE_FORMAT_XRGB4,16,4,1, {"xrgb4", "rgb"}}},   // X1B5G5R5
		// gray series
		/*
		Y16,Y8
		*/
		{"Y16", {IMAGE_FORMAT_Y16,16,16,1, {"y16", "raw"}}},
		{"Y8", {IMAGE_FORMAT_Y8,8,8,1, {"y", "gray", "raw"}}},
		{"Y800", {IMAGE_FORMAT_Y800,8,8,1, {"y800", "raw"}}},
		// BAYER series
		/*
		Y16,Y8
		*/
		{"BAYER8_RGGB", {IMAGE_FORMAT_BAYER8_RGGB,8,8,1, {"raw", "bay", "bayer"}}},
		{"BAYER8_GRBG", {IMAGE_FORMAT_BAYER8_GRBG,8,8,1, {"raw", "bay", "bayer"}}},
		{"BAYER8_BGGR", {IMAGE_FORMAT_BAYER8_BGGR,8,8,1, {"raw", "bay", "bayer"}}},
		{"BAYER8_GBRG", {IMAGE_FORMAT_BAYER8_GBRG,8,8,1, {"raw", "bay", "bayer"}}},
		{"BAYER10_RGGB", {IMAGE_FORMAT_BAYER10_RGGB,16,10,1, {"raw", "bay", "bayer"}}},
		{"BAYER10_GRBG", {IMAGE_FORMAT_BAYER10_GRBG,16,10,1, {"raw", "bay", "bayer"}}},
		{"BAYER10_BGGR", {IMAGE_FORMAT_BAYER10_BGGR,16,10,1, {"raw", "bay", "bayer"}}},
		{"BAYER10_GBRG", {IMAGE_FORMAT_BAYER10_GBRG,16,10,1, {"raw", "bay", "bayer"}}},
		{"BAYER12_RGGB", {IMAGE_FORMAT_BAYER12_RGGB,16,12,1, {"raw", "bay", "bayer"}}},
		{"BAYER12_GRBG", {IMAGE_FORMAT_BAYER12_GRBG,16,12,1, {"raw", "bay", "bayer"}}},
		{"BAYER12_BGGR", {IMAGE_FORMAT_BAYER12_BGGR,16,12,1, {"raw", "bay", "bayer"}}},
		{"BAYER12_GBRG", {IMAGE_FORMAT_BAYER12_GBRG,16,12,1, {"raw", "bay", "bayer"}}},
		{"BAYER16_RGGB", {IMAGE_FORMAT_BAYER16_RGGB,16,16,1, {"raw", "bay", "bayer"}}},
		{"BAYER16_GRBG", {IMAGE_FORMAT_BAYER16_GRBG,16,16,1, {"raw", "bay", "bayer"}}},
		{"BAYER16_BGGR", {IMAGE_FORMAT_BAYER16_BGGR,16,16,1, {"raw", "bay", "bayer"}}},
		{"BAYER16_GBRG", {IMAGE_FORMAT_BAYER16_GBRG,16,16,1, {"raw", "bay", "bayer"}}}
	};



	static inline bool iequals(const std::string& a, const std::string& b) {
		if (a.size() != b.size()) return false;
		std::string a_lower = a;
		std::string b_lower = b;
		std::transform(a_lower.begin(), a_lower.end(), a_lower.begin(), ::tolower);
		std::transform(b_lower.begin(), b_lower.end(), b_lower.begin(), ::tolower);
		return a_lower == b_lower;
	}

	std::vector<int> QuerySupportFormats()
	{
		std::vector<int> suppotedFmts;
		suppotedFmts.clear();
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDescription des = it->second;
			suppotedFmts.push_back(des.format);
		}
		return suppotedFmts;
	}
	unsigned int GetFormatCapability(int format)
	{
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			if (it->second.format == format)
				return it->second.caps;
		}
		return FORMAT_CAP_NONE;
	}
	bool IsFormatReadable(int format)
	{
		return (GetFormatCapability(format) & FORMAT_CAP_READ) != 0;
	}
	bool IsFormatWritable(int format)
	{
		return (GetFormatCapability(format) & FORMAT_CAP_WRITE) != 0;
	}
	std::vector<int> QueryReadableFormats()
	{
		std::vector<int> formats;
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			if (it->second.caps & FORMAT_CAP_READ)
				formats.push_back(it->second.format);
		}
		return formats;
	}
	std::vector<int> QueryWritableFormats()
	{
		std::vector<int> formats;
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			if (it->second.caps & FORMAT_CAP_WRITE)
				formats.push_back(it->second.format);
		}
		return formats;
	}
	int GetFormatIndexIn(const std::vector<int>& formats, int format)
	{
		for (size_t i = 0; i < formats.size(); i++)
		{
			if (formats[i] == format)
				return (int)i;
		}
		return -1;
	}
	bool IsHighBitDepthFormat(int format)
	{
		return format == IMAGE_FORMAT_HEIF_10 || format == IMAGE_FORMAT_HEIF_12 ||
			format == IMAGE_FORMAT_AVIF_10 || format == IMAGE_FORMAT_AVIF_12;
	}
	int GetHighBitDepth(int format)
	{
		switch (format)
		{
		case IMAGE_FORMAT_HEIF_10:
		case IMAGE_FORMAT_AVIF_10:
			return 10;
		case IMAGE_FORMAT_HEIF_12:
		case IMAGE_FORMAT_AVIF_12:
			return 12;
		default:
			return 0;
		}
	}
	int GetBaseFormat(int format)
	{
		switch (format)
		{
		case IMAGE_FORMAT_HEIF_10:
		case IMAGE_FORMAT_HEIF_12:
			return IMAGE_FORMAT_HEIF;
		case IMAGE_FORMAT_AVIF_10:
		case IMAGE_FORMAT_AVIF_12:
			return IMAGE_FORMAT_AVIF;
		default:
			return format;
		}
	}
	bool IsNormalFormat(int format)
	{
		return ((format >= IMAGE_FORMAT_NONE) && (format <= IMAGE_FORMAT_NORMAL_MAX))
			|| IsHighBitDepthFormat(format);
	}
	bool IsYUVFormat(int format)
	{
		return (format > IMAGE_FORMAT_NORMAL_MAX) && (format < IMAGE_FORMAT_YUV_MAX);
	}
	// Returns true and the block width/height (w x h) for NV12 Tiled variants;
	// returns false if the format is not a tiled NV12.
	bool GetTiledBlockSize(int format, int& w, int& h)
	{
		switch (format)
		{
		case IMAGE_FORMAT_NV12_TILED4x2:    w = 4;   h = 2;   return true;
		case IMAGE_FORMAT_NV12_TILED8x4:    w = 8;   h = 4;   return true;
		case IMAGE_FORMAT_NV12_TILED16x8:   w = 16;  h = 8;   return true;
		case IMAGE_FORMAT_NV12_TILED32x16:  w = 32;  h = 16;  return true;
		case IMAGE_FORMAT_NV12_TILED64x32:  w = 64;  h = 32;  return true;
		case IMAGE_FORMAT_NV12_TILED128x64: w = 128; h = 64;  return true;
		case IMAGE_FORMAT_NV12_TILED2x2:    w = 2;   h = 2;   return true;
		case IMAGE_FORMAT_NV12_TILED4x4:    w = 4;   h = 4;   return true;
		case IMAGE_FORMAT_NV12_TILED8x8:    w = 8;   h = 8;   return true;
		case IMAGE_FORMAT_NV12_TILED16x16:  w = 16;  h = 16;  return true;
		case IMAGE_FORMAT_NV12_TILED32x32:  w = 32;  h = 32;  return true;
		case IMAGE_FORMAT_NV12_TILED64x64:  w = 64;  h = 64;  return true;
		case IMAGE_FORMAT_NV12_TILED128x128: w = 128; h = 128; return true;
		default:                            w = 0;   h = 0;   return false;
		}
	}
	bool IsTiledFormat(int format)
	{
		int w, h;
		return GetTiledBlockSize(format, w, h);
	}
	bool IsTiledPaddedFormat(int format)
	{
		switch (format)
		{
		case IMAGE_FORMAT_NV12_TILED2x2:
		case IMAGE_FORMAT_NV12_TILED4x4:
		case IMAGE_FORMAT_NV12_TILED8x8:
		case IMAGE_FORMAT_NV12_TILED16x16:
		case IMAGE_FORMAT_NV12_TILED32x32:
		case IMAGE_FORMAT_NV12_TILED64x64:
		case IMAGE_FORMAT_NV12_TILED128x128:
			return true;
		default:
			return false;
		}
	}
	unsigned int NextPow2(unsigned int v)
	{
		if (v <= 1)
		{
			return v;
		}
		v--;
		v |= v >> 1;
		v |= v >> 2;
		v |= v >> 4;
		v |= v >> 8;
		v |= v >> 16;
		return v + 1;
	}
	unsigned int MortonEncode2D(unsigned int x, unsigned int y, int xBits, int yBits)
	{
		unsigned int index = 0;
		for (int k = 0; k < xBits; k++)
		{
			if ((x >> k) & 1u)
			{
				index |= 1u << (2 * k);
			}
		}
		for (int k = 0; k < yBits; k++)
		{
			if ((y >> k) & 1u)
			{
				index |= 1u << (2 * k + 1);
			}
		}
		return index;
	}
	bool IsRGBFormat(int format)
	{
		return (format > IMAGE_FORMAT_YUV_MAX) && (format < IMAGE_FORMAT_RGB_MAX);
	}
	bool IsGRAYFormat(int format)
	{
		return (format > IMAGE_FORMAT_RGB_MAX) && (format < IMAGE_FORMAT_GRAY_MAX);
	}
	bool IsRAWFormat(int format)
	{
		return (format > IMAGE_FORMAT_GRAY_MAX) && (format < IMAGE_FORMAT_BAYER_MAX);
	}
	int MapStringToFormat(std::string value)
	{
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			if (iequals(it->first, value))
			{
				FormatDescription des = it->second;

				return des.format;
			}
		}
		return -1;
	}
	int GetIndexFromFormat(int value)
	{
		int index = 0;
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDescription des = it->second;
			if (des.format == value)
			{
				return index;
			}
			index++;
		}
		return index;
	}
	std::vector<std::string> GetExtensionsFromFormat(int value)
	{
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDescription des = it->second;
			if (des.format == value)
			{
				return des.extensions;
			}
		}
		return {};
	}
	std::string MapFormatToString(int value)
	{
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDescription des = it->second;
			if (des.format == value)
			{
				return it->first;
			}
		}
		return "";
	}
	unsigned int GetImageDepth(int format)
	{
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDescription des = it->second;
			if (des.format == format)
			{
				return des.depth;
			}
		}
		LOGI("unknown format");
		return 0;
	}
	unsigned int GetImageBitsPerPix(int format)
	{
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDescription des = it->second;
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
		LOGI("unknown format");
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
			LOGI("unknown format");
			break;
		}
		return bitsPerPix;
#endif
	}
#define ALIGN_UP(x, align) (((x) + (align) - 1) / (align) * (align))
	unsigned int GetImageStride(int format, int width, int alignment)
	{
		std::map<std::string, FormatDescription>::iterator it;
		for (it = formatStringMap.begin(); it != formatStringMap.end(); it++)
		{
			FormatDescription des = it->second;
			if (des.format == format)
			{
				int bits = GetImageBitsPerPix(format);
				return ALIGN_UP(width * bits / 8, alignment);
			}
		}
		LOGI("unknown format");
		return 0;
#if 0
		unsigned int	stride = ALIGN_UP(width, alignment);
		switch (format)
		{
			// YUV444 series
		case IMAGE_FORMAT_YUV:
		case IMAGE_FORMAT_RGB24:
		case IMAGE_FORMAT_BGR24:
			stride = ALIGN_UP(width * 3, alignment);
			break;
		case IMAGE_FORMAT_AYUV:
			stride = ALIGN_UP(width * 4, alignment);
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
			stride = ALIGN_UP(width, alignment);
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
			stride = ALIGN_UP(width * 2, alignment);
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
			stride = ALIGN_UP(width * 4, alignment);
			break;
		case IMAGE_FORMAT_ARGB64:
		case IMAGE_FORMAT_ABGR64:
			stride = ALIGN_UP(width * 8, alignment);
			break;
		default:
			LOGI("unknown format");
			break;
		}
		return stride;
#endif
	}
	unsigned int CalculateImageSize(unsigned int width, unsigned int height, int format)
	{
		// Morton-swizzled NV12: the buffer holds two separate planes. Each
		// plane is a pow2-extended tile grid (allocX x allocY blocks); tiles
		// are Morton-ordered and pixels inside a tile are Morton-swizzled.
		// The UV plane follows the Y plane contiguously and is half its size.
		if (IsTiledFormat(format))
		{
			int bw = 0, bh = 0;
			if (!GetTiledBlockSize(format, bw, bh) || width == 0 || height == 0)
			{
				LOGI(" unsupport image size");
				return 0;
			}
			if (!IsTiledPaddedFormat(format) &&
				((width % bw) != 0 || (height % bh) != 0))
			{
				LOGI("NV12 Tiled %d requires width/height divisible by %d/%d", format, bw, bh);
				return 0;
			}
			const uint64_t tilesX = ((uint64_t)width + bw - 1) / bw;
			const uint64_t tilesY = ((uint64_t)height + bh - 1) / bh;
			const uint64_t allocX = NextPow2((unsigned int)tilesX);
			const uint64_t allocY = NextPow2((unsigned int)tilesY);
			const uint64_t yPlaneBytes = allocX * allocY * (uint64_t)bw * bh;
			const uint64_t totalBytes = yPlaneBytes + yPlaneBytes / 2;
			if (totalBytes > (uint64_t)UINT32_MAX)
			{
				LOGI(" image size overflow");
				return 0;
			}
			return (unsigned int)totalBytes;
		}
		unsigned int bitsPerPix = GetImageBitsPerPix(format);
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