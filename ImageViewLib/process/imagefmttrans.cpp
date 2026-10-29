#include "imagefmttrans.h"
#include "imagepixel.h"
#include "imagedefines.h"
#include "imageutils.h"
#include "log.h"
#include <assert.h>
#include <cstdint>
#include <vector>
using namespace Format;
using namespace Pixel;

#define DEFINE_TRANSTR_ALGORITHM(a, b)             \
    static int g_algorithm_##a##To##b = 0;         \
    int Set##a##To##b##Algorithm(int algorithm)    \
    {                                              \
        g_algorithm_##a##To##b = algorithm;        \
        return 0;                                  \
    }

#define GET_TRANSTR_ALGORITHM(a, b) g_algorithm_##a##To##b
/*
BT601
Y = 0.257*R + 0.504*G + 0.098*B + 16;
U = 0.439*B - 0.291*G - 0.148*R + 128;
V = 0.439*R - 0.368*G - 0.071*B + 128;

R = 1.164*(Y-16) + 1.596*(V-128);
G = 1.164*(Y-16) - 0.392*(U-128) - 0.812*(V-128);
B = 1.164*(Y-16) + 2.016*(U-128);


BT709
Y = 0.183*R + 0.614*G + 0.062*B + 16;
U = 0.439*B - 0.339*G - 0.101*R + 128;
V = 0.439*R - 0.399*G - 0.040*B + 128;

R = 1.164*(Y-16) + 1.792*(V-128);
G = 1.164*(Y-16) - 0.213*(U-128) - 0.534*(V-128);
B = 1.164*(Y-16) + 2.114*(U-128);
*/

static long long rgb_yr[256], rgb_yg[256], rgb_yb[256];
static long long rgb_ur[256], rgb_ug[256], rgb_ub[256];
static long long rgb_vr[256], rgb_vg[256], rgb_vb[256];

static int init_rgb_to_yuv_table_flag = 0;
void InitRGBToYUVTable()
{
	// Y = 16  + 0.257 * R + 0.504 * g + 0.098 * b
	// Cb = 128 - 0.148 * R - 0.291 * g + 0.439 * b
	// Cr = 128 + 0.439 * R - 0.368 * g - 0.071 * b
	// it can almostly equal to:
	// Y = (16384  + 263 * R + 516 * g + 100 * b)/1024
	// Cb = (131072 - 152 * R - 298 * g + 450 * b)/1024
	// Cr = (131072 + 450 * R - 377 * g - 73 * b)/1024
	int i;

	for (i = 0; i < 256; i++)
	{

		rgb_yr[i] = (263 * i + 16384) >> 10;
		rgb_ur[i] = (131072 - 152 * i) >> 10;
		rgb_vr[i] = (131072 + 450 * i) >> 10;
		rgb_yg[i] = (516 * i) >> 10;
		rgb_ug[i] = (298 * i) >> 10;
		rgb_vg[i] = (377 * i) >> 10;
		rgb_yb[i] = (100 * i) >> 10;
		rgb_ub[i] = (450 * i) >> 10;
		rgb_vb[i] = (73 * i) >> 10;
	}
}
DEFINE_TRANSTR_ALGORITHM(RGB, YUV)
int RGBToYUV(unsigned char* rgb, int rgb_format, unsigned char* yuv, int yuv_format, unsigned int width, unsigned int height)
{
	unsigned char y, u, v, a;
	if (init_rgb_to_yuv_table_flag == 0)
	{
		InitRGBToYUVTable();
		init_rgb_to_yuv_table_flag = 1;
	}
	for (unsigned int i = 0; i < width; i++)
		for (unsigned int j = 0; j < height; j++)
		{
			PixPos pos = { i, j };
			PixValue readValue;
			if (GetPixValueByFormat(rgb, width, height, readValue, pos, rgb_format))
			{
				LOGE("get value by format %s failed ", MapFormatToString(rgb_format).c_str());
				return -1;
			}
			y = MAX(0, MIN(255, (rgb_yr[readValue.x] + rgb_yg[readValue.y] + rgb_yb[readValue.z]))); // R value
			u = MAX(0, MIN(255, (rgb_ur[readValue.x] - rgb_ug[readValue.y] + rgb_ub[readValue.z]))); // B value
			v = MAX(0, MIN(255, (rgb_vr[readValue.x] - rgb_vg[readValue.y] - rgb_vb[readValue.z]))); // G value
			a = readValue.a;
			PixValue writeValue = { y, u, v, a };
			if (SetPixValueByFormat(yuv, width, height, writeValue, pos, yuv_format))
			{
				LOGE("set value by format %s failed ", MapFormatToString(rgb_format).c_str());
				return -1;
			}
		}
	return 0;
}

DEFINE_TRANSTR_ALGORITHM(RGB, RGB)
int RGBToRGB(unsigned char* src, int src_format, unsigned char* dst, int dst_format, unsigned int width, unsigned int height)
{
	unsigned char r, g, b, a;
	for (unsigned int i = 0; i < width; i++)
		for (unsigned int j = 0; j < height; j++)
		{
			PixPos pos = { i, j };
			PixValue readValue;
			if (GetPixValueByFormat(src, width, height, readValue, pos, src_format))
			{
				LOGE("get value by format %s failed ", MapFormatToString(src_format).c_str());
				return -1;
			}
			r = readValue.x;
			g = readValue.y;
			b = readValue.z;
			a = readValue.a;
			PixValue writeValue = { r, g, b, a };
			if (SetPixValueByFormat(dst, width, height, writeValue, pos, dst_format))
			{
				LOGE("set value by format %s failed ", MapFormatToString(dst_format).c_str());
				return -1;
			}
		}
	return 0;
}

DEFINE_TRANSTR_ALGORITHM(RGB, RAW)
int RGBToRaw(unsigned char* src, int src_format, unsigned char* dst, int dst_format, unsigned int width, unsigned int height)
{
	return RGBToRGB(src, src_format, dst, dst_format, width, height);
}
/*
BT601
Y = 0.257*R + 0.504*G + 0.098*B + 16;
U = 0.439*B - 0.291*G - 0.148*R + 128;
V = 0.439*R - 0.368*G - 0.071*B + 128;

R = 1.164*(Y-16) + 1.596*(V-128);
G = 1.164*(Y-16) - 0.392*(U-128) - 0.812*(V-128);
B = 1.164*(Y-16) + 2.016*(U-128);


BT709
Y = 0.183*R + 0.614*G + 0.062*B + 16;
U = 0.439*B - 0.339*G - 0.101*R + 128;
V = 0.439*R - 0.399*G - 0.040*B + 128;

R = 1.164*(Y-16) + 1.792*(V-128);
G = 1.164*(Y-16) - 0.213*(U-128) - 0.534*(V-128);
B = 1.164*(Y-16) + 2.114*(U-128);
*/
static long long yuv_y[256], yuv_u1[256], yuv_u2[256], yuv_v1[256], yuv_v2[256];
#define BITS_TRANSFER 13
/*
 * original formula :
 * R = 1.164*Y + 1.596 * V - 222.9
 * G = 1.164*Y - 0.391 * U - 0.813 * V+ 135.5
 * B = 1.164*Y + 2.018 * U- 276.9
 */
static int init_yuv_to_rgb_table_flag = 0; // just do it once
void InitYUVToRGBTable()
{
	//     R = 1.164*Y + 1.596 * V - 222.9
	//     G = 1.164*Y - 0.391 * U - 0.813 * V+ 135.5
	//     B = 1.164*Y + 2.018 * U- 276.9
	// it can almostly equal to:
	//     R = (9535*Y + 13074 * V - 1825997)/8192
	//     G = (9535*Y - 3203 * U - 6660 * V+ 1110016)/8192
	//     B = (9535*Y + 16531 * U- 2268364)/8192
	// Initialize table
	for (int i = 0; i < 256; i++)
	{
		yuv_y[i] = (9535 * i);
		yuv_u1[i] = (3203 * i);
		yuv_u2[i] = (16531 * i - 2268364);
		yuv_v1[i] = (13074 * i - 1825997);
		yuv_v2[i] = (6660 * i - 1110016);
	}
}

DEFINE_TRANSTR_ALGORITHM(YUV, RGB)
int YUVToRGB(unsigned char* yuv, int yuv_format, unsigned char* rgb, int rgb_format, unsigned int width, unsigned int height)
{
	unsigned char r, g, b, a;
	if (init_yuv_to_rgb_table_flag == 0)
	{
		InitYUVToRGBTable();
		init_yuv_to_rgb_table_flag = 1;
	}
	//start_time = ImageUtils::GetCurrentTime();
	//LOGD("start yuv to rgb process at %lu", start_time);
	for (unsigned int i = 0; i < width; i++)
		for (unsigned int j = 0; j < height; j++)
		{
			PixPos pos = { i, j };
			PixValue readValue;
			if (GetPixValueByFormat(yuv, width, height, readValue, pos, yuv_format))
			{
				LOGE("get value by format %s failed", MapFormatToString(yuv_format).c_str());
				return -1;
			}
			r = MAX(0, MIN(255, (yuv_y[readValue.x] + yuv_v1[readValue.z]) >> BITS_TRANSFER));                         // R value
			g = MAX(0, MIN(255, (yuv_y[readValue.x] - yuv_u1[readValue.y] - yuv_v2[readValue.z]) >> BITS_TRANSFER)); // B value
			b = MAX(0, MIN(255, (yuv_y[readValue.x] + yuv_u2[readValue.y]) >> BITS_TRANSFER));                         // G value
			a = readValue.a;
			PixValue writeValue = { r, g, b, a };
			if (SetPixValueByFormat(rgb, width, height, writeValue, pos, rgb_format))
			{
				LOGE("set value by format %s failed", MapFormatToString(rgb_format).c_str());
				return -1;
			}
		}
	//stop_time = ImageUtils::GetCurrentTime();
	//LOGD("finish yuv to rgb process at %lu", stop_time);
	//LOGD("yuv to rgb process cost %lu us", stop_time - start_time);
	return 0;
}

DEFINE_TRANSTR_ALGORITHM(YUV, YUV)
int YUVToYUV(unsigned char* src, int src_format, unsigned char* dst, int dst_format, unsigned int width, unsigned int height)
{
	unsigned char y, u, v, a;
	for (unsigned int i = 0; i < width; i++)
		for (unsigned int j = 0; j < height; j++)
		{
			PixPos pos = { i, j };
			PixValue readValue;
			if (GetPixValueByFormat(src, width, height, readValue, pos, src_format))
			{
				LOGE("get value by format %s failed", MapFormatToString(src_format).c_str());
				return -1;
			}
			y = readValue.x;
			u = readValue.y;
			v = readValue.z;
			a = readValue.a;
			PixValue writeValue = { y, u, v, a };
			if (SetPixValueByFormat(dst, width, height, writeValue, pos, dst_format))
			{
				LOGE("set value by format %s failed", MapFormatToString(dst_format).c_str());
				return -1;
			}
		}
	return 0;
}
extern int BayerHQLinear(const uint8_t* bayer, uint8_t* rgb, int sx, int sy, int tile);
extern int BayerBilinear(const uint8_t* bayer, uint8_t* rgb, int sx, int sy, int tile);
extern int BayerNearest(const uint8_t* bayer, uint8_t* rgb888, int width, int height, int tile);
extern int BayerEdgeSense(const uint8_t* bayer, uint8_t* rgb, int sx, int sy, int tile);

static int BayerBitDepth(int format)
{
	switch (format)
	{
	case IMAGE_FORMAT_BAYER10_RGGB:
	case IMAGE_FORMAT_BAYER10_GRBG:
	case IMAGE_FORMAT_BAYER10_BGGR:
	case IMAGE_FORMAT_BAYER10_GBRG:
		return 10;
	case IMAGE_FORMAT_BAYER12_RGGB:
	case IMAGE_FORMAT_BAYER12_GRBG:
	case IMAGE_FORMAT_BAYER12_BGGR:
	case IMAGE_FORMAT_BAYER12_GBRG:
		return 12;
	case IMAGE_FORMAT_BAYER16_RGGB:
	case IMAGE_FORMAT_BAYER16_GRBG:
	case IMAGE_FORMAT_BAYER16_BGGR:
	case IMAGE_FORMAT_BAYER16_GBRG:
		return 16;
	default:
		return 8;
	}
}

static int BayerPattern8Format(int format)
{
	switch (format)
	{
	case IMAGE_FORMAT_BAYER10_RGGB:
	case IMAGE_FORMAT_BAYER12_RGGB:
	case IMAGE_FORMAT_BAYER16_RGGB:
		return IMAGE_FORMAT_BAYER8_RGGB;
	case IMAGE_FORMAT_BAYER10_GRBG:
	case IMAGE_FORMAT_BAYER12_GRBG:
	case IMAGE_FORMAT_BAYER16_GRBG:
		return IMAGE_FORMAT_BAYER8_GRBG;
	case IMAGE_FORMAT_BAYER10_BGGR:
	case IMAGE_FORMAT_BAYER12_BGGR:
	case IMAGE_FORMAT_BAYER16_BGGR:
		return IMAGE_FORMAT_BAYER8_BGGR;
	case IMAGE_FORMAT_BAYER10_GBRG:
	case IMAGE_FORMAT_BAYER12_GBRG:
	case IMAGE_FORMAT_BAYER16_GBRG:
		return IMAGE_FORMAT_BAYER8_GBRG;
	default:
		return format;
	}
}

DEFINE_TRANSTR_ALGORITHM(RAW, RGB)
int RawToRGB(unsigned char* src, int src_format, unsigned char* dst, int dst_format, unsigned int width, unsigned int height)
{
	if (IsRAWFormat(src_format) && IsRGBFormat(dst_format))
	{
		uint8_t* rgb24 = NULL;
		if (dst_format == IMAGE_FORMAT_RGB24)
		{
			rgb24 = dst;
		}
		else
		{
			rgb24 = (uint8_t*)calloc(1, width * height * 3);
		}

		const uint8_t* bayer = src;
		int bayer_format = src_format;
		const int depth = BayerBitDepth(src_format);
		std::vector<uint8_t> downsampled;
		if (depth > 8)
		{
			const size_t count = static_cast<size_t>(width) * height;
			downsampled.resize(count);
			const uint16_t* src16 = reinterpret_cast<const uint16_t*>(src);
			const int shift = depth - 8;
			for (size_t i = 0; i < count; ++i)
			{
				downsampled[i] = static_cast<uint8_t>(src16[i] >> shift);
			}
			bayer = downsampled.data();
			bayer_format = BayerPattern8Format(src_format);
		}

		switch (GET_TRANSTR_ALGORITHM(RAW, RGB))
		{
		case TRANSFER_ALGORITHM_DEFAULT:
		case TRANSFER_ALGORITHM_RAW2RGB_BILINEAR:
			BayerBilinear(bayer, rgb24, width, height, bayer_format);
			break;
		case TRANSFER_ALGORITHM_RAW2RGB_NEAREST:
			BayerNearest(bayer, rgb24, width, height, bayer_format);
			break;
		case TRANSFER_ALGORITHM_RAW2RGB_HQLINEAR:
			BayerHQLinear(bayer, rgb24, width, height, bayer_format);
			break;
		case TRANSFER_ALGORITHM_RAW2RGB_EDGE_SENSE:
			BayerEdgeSense(bayer, rgb24, width, height, bayer_format);
			break;
		default:
			LOGE("not supporter algorithm value %d in raw to rgb", GET_TRANSTR_ALGORITHM(RAW, RGB));
			break;
		}
		if (dst_format != IMAGE_FORMAT_RGB24)
		{
			RGBToRGB(rgb24, IMAGE_FORMAT_RGB24, dst, dst_format, width, height);
			free(rgb24);
		}
	}
	else
	{
		LOGE("not supporter src format %s to rgb", MapFormatToString(src_format).c_str());
	}
	return 0;
}

DEFINE_TRANSTR_ALGORITHM(RAW, RAW)
int RawToRaw(unsigned char* src, int src_format, unsigned char* dst, int dst_format, unsigned int width, unsigned int height)
{
	return 0;
}