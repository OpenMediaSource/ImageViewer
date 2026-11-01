#include "imagefmttrans.h"
#include "imagecolormatrix.h"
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
All conversions use limited range (studio swing): Y in [16,235], UV in [16,240].
Supported matrices: BT.601 (Kr=0.299 Kb=0.114), BT.709 (Kr=0.2126 Kb=0.0722)
and BT.2020 (Kr=0.2627 Kb=0.0593); the active one is selected by
GetYuvColorMatrix() (environment variable IMAGE_YUV_COLOR_MATRIX or
imageConfig.txt, default BT.601). See imagecolormatrix.h.

BT601 (Kr=0.299 Kb=0.114)
Y = 0.257*R + 0.504*G + 0.098*B + 16;
U = 0.439*B - 0.291*G - 0.148*R + 128;
V = 0.439*R - 0.368*G - 0.071*B + 128;

R = 1.164*(Y-16) + 1.596*(V-128);
G = 1.164*(Y-16) - 0.392*(U-128) - 0.812*(V-128);
B = 1.164*(Y-16) + 2.016*(U-128);


BT709 (Kr=0.2126 Kb=0.0722)
Y = 0.183*R + 0.614*G + 0.062*B + 16;
U = 0.439*B - 0.339*G - 0.101*R + 128;
V = 0.439*R - 0.399*G - 0.040*B + 128;

R = 1.164*(Y-16) + 1.793*(V-128);
G = 1.164*(Y-16) - 0.213*(U-128) - 0.533*(V-128);
B = 1.164*(Y-16) + 2.112*(U-128);


BT2020 (Kr=0.2627 Kb=0.0593)
Y = 0.226*R + 0.578*G + 0.051*B + 16;
U = 0.439*B - 0.317*G - 0.123*R + 128;
V = 0.439*R - 0.404*G - 0.035*B + 128;

R = 1.164*(Y-16) + 1.679*(V-128);
G = 1.164*(Y-16) - 0.187*(U-128) - 0.650*(V-128);
B = 1.164*(Y-16) + 2.142*(U-128);
*/

// ============================================================================
// RGB -> YUV fixed-point coefficient sets (scaled by 1024, applied with >>10).
//   Y  = (16384  + yR*R + yG*G + yB*B) >> 10
//   Cb = (131072 - cbR*R - cbG*G + cbB*B) >> 10
//   Cr = (131072 + crR*R - crG*G - crB*B) >> 10
// BT.601 keeps the historical constants verbatim so default output is
// bit-identical to previous releases.
// ============================================================================
struct RgbToYuvCoef {
    int yR, yG, yB;
    int cbR, cbG, cbB;
    int crR, crG, crB;
};

static const RgbToYuvCoef g_rgbToYuvCoef[YUV_MATRIX_MAX] = {
    // BT.601
    { 263, 516, 100, 152, 298, 450, 450, 377, 73 },
    // BT.709
    { 187, 629, 63, 103, 347, 450, 450, 409, 41 },
    // BT.2020
    { 231, 596, 52, 126, 324, 450, 450, 414, 36 },
};

static long long rgb_yr[256], rgb_yg[256], rgb_yb[256];
static long long rgb_ur[256], rgb_ug[256], rgb_ub[256];
static long long rgb_vr[256], rgb_vg[256], rgb_vb[256];

static int rgbToYuvTableMatrix = -1; // matrix the tables were built for
void InitRGBToYUVTable(int matrix)
{
	const RgbToYuvCoef& c = g_rgbToYuvCoef[matrix];
	int i;

	for (i = 0; i < 256; i++)
	{
		rgb_yr[i] = (c.yR * i + 16384) >> 10;
		rgb_ur[i] = (131072 - c.cbR * i) >> 10;
		rgb_vr[i] = (131072 + c.crR * i) >> 10;
		rgb_yg[i] = (c.yG * i) >> 10;
		rgb_ug[i] = (c.cbG * i) >> 10;
		rgb_vg[i] = (c.crG * i) >> 10;
		rgb_yb[i] = (c.yB * i) >> 10;
		rgb_ub[i] = (c.cbB * i) >> 10;
		rgb_vb[i] = (c.crB * i) >> 10;
	}
}
DEFINE_TRANSTR_ALGORITHM(RGB, YUV)
int RGBToYUV(unsigned char* rgb, int rgb_format, unsigned char* yuv, int yuv_format, unsigned int width, unsigned int height)
{
	unsigned char y, u, v, a;
	int matrix = GetYuvColorMatrix();
	if (rgbToYuvTableMatrix != matrix)
	{
		InitRGBToYUVTable(matrix);
		rgbToYuvTableMatrix = matrix;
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
// ============================================================================
// YUV -> RGB fixed-point coefficient sets (scaled by 8192, BITS_TRANSFER=13).
//   R = (y*Y + rV*V + rOff) >> 13
//   G = (y*Y - gU*U - gV*V + gOff) >> 13
//   B = (y*Y + bU*U + bOff) >> 13
// The 1.164 luma gain is identical for every limited-range matrix, so the
// legacy BT.601 constant is shared; chroma gains and offsets are derived per
// matrix from the exact integer constants (Y=16,UV=128 maps to black).
// ============================================================================
#define BITS_TRANSFER 13
struct YuvToRgbCoef {
    int y;
    int rV, rOff;
    int gU, gV, gOff;
    int bU, bOff;
};

static const YuvToRgbCoef g_yuvToRgbCoef[YUV_MATRIX_MAX] = {
    // BT.601 (legacy constants kept verbatim)
    { 9535, 13074, -1825997, 3203, 6660, 1110016, 16531, -2268364 },
    // BT.709
    { 9535, 14686, -2032368, 1746, 4366, 629776, 17306, -2367728 },
    // BT.2020
    { 9535, 13750, -1912560, 1535, 5328, 725904, 17544, -2398192 },
};

static long long yuv_y[256], yuv_u1[256], yuv_u2[256], yuv_v1[256], yuv_v2[256];

static int yuvToRgbTableMatrix = -1; // matrix the tables were built for
void InitYUVToRGBTable(int matrix)
{
	const YuvToRgbCoef& c = g_yuvToRgbCoef[matrix];
	// Initialize table
	for (int i = 0; i < 256; i++)
	{
		yuv_y[i] = (c.y * i);
		yuv_u1[i] = (c.gU * i);
		yuv_u2[i] = (c.bU * i + c.bOff);
		yuv_v1[i] = (c.rV * i + c.rOff);
		// g is evaluated as y - u1 - v2, so the g offset is stored negated
		yuv_v2[i] = (c.gV * i - c.gOff);
	}
}

DEFINE_TRANSTR_ALGORITHM(YUV, RGB)
int YUVToRGB(unsigned char* yuv, int yuv_format, unsigned char* rgb, int rgb_format, unsigned int width, unsigned int height)
{
	unsigned char r, g, b, a;
	int matrix = GetYuvColorMatrix();
	if (yuvToRgbTableMatrix != matrix)
	{
		InitYUVToRGBTable(matrix);
		yuvToRgbTableMatrix = matrix;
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
			g = MAX(0, MIN(255, (yuv_y[readValue.x] - yuv_u1[readValue.y] - yuv_v2[readValue.z]) >> BITS_TRANSFER)); // G value
			b = MAX(0, MIN(255, (yuv_y[readValue.x] + yuv_u2[readValue.y]) >> BITS_TRANSFER));                         // B value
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