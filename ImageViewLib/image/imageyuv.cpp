#include <map>
#include <vector>
#include <math.h>
#include <assert.h>
#if defined(_WIN32)
#include <malloc.h>
#elif defined(__APPLE__)
#include <malloc/malloc.h>
#else
#include <malloc.h>
#endif
#include <string.h>

#include "log.h"
#include "imagepixel.h"
using namespace Format;
using namespace Pixel;

static int CountPow2Bits(unsigned int v)
{
	int bits = 0;
	while (v > 1)
	{
		v >>= 1;
		bits++;
	}
	return bits;
}

int SetYUVValueByFormat(unsigned char* src, unsigned int width, unsigned int height, PixValue& value, PixPos& pos, int yuv_format)
{
	if (IsYUVFormat((ImgFormat)yuv_format) == false)
	{
		LOGE("only support YUV formats to set");
		return -1;
	}
	if (yuv_format == IMAGE_FORMAT_YUV)
	{
		int pix_stride = 3;
		*(src + (pos.y * width + pos.x) * pix_stride) = value.x;
		*(src + (pos.y * width + pos.x) * pix_stride + 1) = value.y;
		*(src + (pos.y * width + pos.x) * pix_stride + 2) = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_AYUV)
	{
		int pix_stride = 4;
		*(src + (pos.y * width + pos.x) * pix_stride) = value.a;
		*(src + (pos.y * width + pos.x) * pix_stride + 1) = value.x;
		*(src + (pos.y * width + pos.x) * pix_stride + 2) = value.y;
		*(src + (pos.y * width + pos.x) * pix_stride + 3) = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_YUY2)
	{
		int pix_stride = 2;
		if (pos.x % 2)
		{
			*(src + (pos.y * width + pos.x) * pix_stride) = value.x;
			*(src + (pos.y * width + pos.x) * pix_stride + 1) = value.y;
		}
		else
		{
			*(src + (pos.y * width + pos.x) * pix_stride) = value.x;
			*(src + (pos.y * width + pos.x) * pix_stride + 1) = value.z;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_444P)
	{
		*(src + pos.y * width + pos.x) = value.x;
		*(src + width * height + pos.y * width + pos.x) = value.y;
		*(src + width * height * 2 + pos.y * width + pos.x) = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_YV24)
	{
		*(src + pos.y * width + pos.x) = value.x;
		*(src + width * height + pos.y * width + pos.x) = value.z;
		*(src + width * height * 2 + pos.y * width + pos.x) = value.y;
	}
	else if (yuv_format == IMAGE_FORMAT_YV32)
	{
		*(src + pos.y * width + pos.x) = value.x;
		*(src + width * height + pos.y * width + pos.x) = value.z;
		*(src + width * height * 2 + pos.y * width + pos.x) = value.y;
		*(src + width * height * 3 + pos.y * width + pos.x) = value.a;
	}
	else if (yuv_format == IMAGE_FORMAT_Y410)
	{
		int pix_stride = 4;
		float factor = (pow(2, 8) - 1) / (pow(2, 10) - 1);
		float factor_a = (pow(2, 8) - 1) / (pow(2, 2) - 1);
		unsigned short sa = value.a / factor_a;
		unsigned short sz = value.z / factor;
		unsigned short sx = value.x / factor;
		unsigned short sy = value.y / factor;

		unsigned char a = (sa << 6) + ((sz & 0x3f0) >> 4);
		unsigned char z = ((sz & 0x0f) << 4) + ((sx & 0x3c) >> 6);
		unsigned char x = ((sx & 0x3f) << 2) + ((sy & 0x300) >> 8);
		unsigned char y = sy & 0xff;

		*(src + (pos.y * width + pos.x) * pix_stride) = a;
		*(src + (pos.y * width + pos.x) * pix_stride + 1) = z;
		*(src + (pos.y * width + pos.x) * pix_stride + 2) = x;
		*(src + (pos.y * width + pos.x) * pix_stride + 3) = y;
	}
	else if (yuv_format == IMAGE_FORMAT_Y416)
	{
		int pix_stride = 8;
		float factor = (pow(2, 8) - 1) / (pow(2, 16) - 1);
		unsigned short a = value.a / factor;
		unsigned short z = value.z / factor;
		unsigned short x = value.x / factor;
		unsigned short y = value.y / factor;
		*(src + (pos.y * width + pos.x) * pix_stride) = a & 0xff00;
		*(src + (pos.y * width + pos.x) * pix_stride + 1) = a & 0xff;
		*(src + (pos.y * width + pos.x) * pix_stride + 2) = z & 0xff00;
		*(src + (pos.y * width + pos.x) * pix_stride + 3) = z & 0xff;
		*(src + (pos.y * width + pos.x) * pix_stride + 4) = x & 0xff00;
		*(src + (pos.y * width + pos.x) * pix_stride + 5) = x & 0xff;
		*(src + (pos.y * width + pos.x) * pix_stride + 6) = y & 0xff00;
		*(src + (pos.y * width + pos.x) * pix_stride + 7) = y & 0xff;
	}

	else if (yuv_format == IMAGE_FORMAT_VYUY)
	{
		int pix_stride = 2;
		int index = pos.x;
		unsigned char* y = (src + (pos.y * width + index) * pix_stride + 1);
		unsigned char* uv = (src + (pos.y * width + index) * pix_stride);
		if (pos.y % 2 == 0)
		{
			*y = value.x;
			*uv = value.y;
		}
		else
		{
			*y = value.x;
			*uv = value.z;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_YVYU)
	{
		int pix_stride = 2;
		int index = pos.x;
		unsigned char* y = (src + (pos.y * width + index) * pix_stride + 1);
		unsigned char* uv = (src + (pos.y * width + index) * pix_stride);
		if (pos.y % 2 == 1)
		{
			*y = value.x;
			*uv = value.y;
		}
		else
		{
			*y = value.x;
			*uv = value.z;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_P208)
	{
		int pix_stride = 2;
		int index = pos.x / 2;
		unsigned char* y = (src + pos.y * width + pos.x);
		unsigned char* u = (src + width * height + pos.y * width + index * pix_stride);
		unsigned char* v = (src + width * height + pos.y * width + index * pix_stride + 1);
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_422H)
	{
		int index = pos.x / 2;
		unsigned char* y = (src + pos.y * width + pos.x);
		unsigned char* u = (src + width * height + pos.y * width / 2 + index);
		unsigned char* v = (src + width * height + width * height / 2 + pos.y * width / 2 + index);
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_Y210)
	{
		int pix_stride = 2;
		int index = pos.x / 2;
		unsigned char* tfx0 = (src + (pos.y * width + index) * pix_stride);
		unsigned char* tfx1 = (src + (pos.y * width + index) * pix_stride + 1);
		unsigned char* tfy0 = (src + (pos.y * width + index) * pix_stride + 2);
		unsigned char* tfy1 = (src + (pos.y * width + index) * pix_stride + 3);

		float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
		unsigned short y = value.x;
		unsigned short u = value.y;
		unsigned short v = value.z;
		y *= factor;
		u *= factor;
		v *= factor;
		if (pos.x % 2)
		{
			*tfx0 = y & 0xff00;
			*tfx1 = y & 0xc0;
			*tfy0 = u & 0xff00;
			*tfy1 = u & 0xc0;
		}
		else
		{
			*tfx0 = y & 0xff00;
			*tfx1 = y & 0xc0;
			*tfy0 = v & 0xff00;
			*tfy1 = v & 0xc0;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_Y216)
	{
		int pix_stride = 2;
		int index = pos.x / 2;
		unsigned char* tfx0 = (src + (pos.y * width + index) * pix_stride);
		unsigned char* tfx1 = (src + (pos.y * width + index) * pix_stride + 1);
		unsigned char* tfy0 = (src + (pos.y * width + index) * pix_stride + 2);
		unsigned char* tfy1 = (src + (pos.y * width + index) * pix_stride + 3);

		float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
		unsigned short y = value.x;
		unsigned short u = value.y;
		unsigned short v = value.z;
		y *= factor;
		u *= factor;
		v *= factor;
		if (pos.x % 2)
		{
			*tfx0 = y & 0xff00;
			*tfx1 = y & 0xff;
			*tfy0 = u & 0xff00;
			*tfy1 = u & 0xff;
		}
		else
		{
			*tfx0 = y & 0xff00;
			*tfx1 = y & 0xff;
			*tfy0 = v & 0xff00;
			*tfy1 = v & 0xff;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_P010)
	{

		const int nv_step = width * height;
		int nv_index = (pos.y / 2) * width + (pos.x / 2) * 2;
		unsigned short* y_p = ((unsigned short*)src + pos.y * width + pos.x);
		unsigned short* u_p = ((unsigned short*)src + nv_step + nv_index);
		unsigned short* v_p = ((unsigned short*)src + nv_step + nv_index + 1);

		unsigned short y = value.x;
		unsigned short u = value.y;
		unsigned short v = value.z;
		*y_p = (y << 8) | ((y & 0xc0) >> 6);
		*u_p = (u << 8) | ((u & 0xc0) >> 6);
		*v_p = (v << 8) | ((v & 0xc0) >> 6);
	}
	else if (yuv_format == IMAGE_FORMAT_P016)
	{
		const int nv_step = width * height;
		int nv_index = (pos.y / 2) * width + (pos.x / 2) * 2;
		unsigned short* y_p = ((unsigned short*)src + pos.y * width + pos.x);
		unsigned short* u_p = ((unsigned short*)src + nv_step + nv_index);
		unsigned short* v_p = ((unsigned short*)src + nv_step + nv_index + 1);
		unsigned short y = value.x;
		unsigned short u = value.y;
		unsigned short v = value.z;
		*y_p = (y << 8) | ((y & 0xc0) >> 6);
		*u_p = (u << 8) | ((u & 0xc0) >> 6);
		*v_p = (v << 8) | ((v & 0xc0) >> 6);
	}
	else if (yuv_format == IMAGE_FORMAT_NV12)
	{
		const int nv_step = width * height;
		int nv_index = (pos.y / 2) * width + (pos.x / 2) * 2;
		unsigned char* y = (src + pos.y * width + pos.x);
		unsigned char* u = (src + nv_step + nv_index);
		unsigned char* v = (src + nv_step + nv_index + 1);
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else if (IsTiledFormat(yuv_format))
	{
		int bw = 0, bh = 0;
		if (!GetTiledBlockSize(yuv_format, bw, bh))
		{
			LOGE("unsupported NV12 Tiled format %d", yuv_format);
			return -1;
		}
		const bool padded = IsTiledPaddedFormat(yuv_format);
		if (!padded && ((width % bw) != 0 || (height % bh) != 0))
		{
			LOGE("NV12 Tiled %d requires width/height divisible by %d/%d", yuv_format, bw, bh);
			return -1;
		}
		const unsigned int tilesX = (width + bw - 1) / bw;
		const unsigned int tilesY = (height + bh - 1) / bh;
		const unsigned int allocX = NextPow2(tilesX);
		const unsigned int allocY = NextPow2(tilesY);
		const int gridXBits = CountPow2Bits(allocX);
		const int gridYBits = CountPow2Bits(allocY);
		const int blockXBits = CountPow2Bits((unsigned int)bw);
		const int blockYBits = CountPow2Bits((unsigned int)bh);
		const unsigned int tx = pos.x / bw;
		const unsigned int ty = pos.y / bh;
		const unsigned int xInTile = pos.x % bw;
		const unsigned int yInTile = pos.y % bh;
		const unsigned int tileBytes = (unsigned int)bw * bh;
		const unsigned int yPlaneBytes = allocX * allocY * tileBytes;
		const unsigned int yTileOffset =
			MortonEncode2D(tx, ty, gridXBits, gridYBits) * tileBytes;
		unsigned char* y = src + yTileOffset +
			MortonEncode2D(xInTile, yInTile, blockXBits, blockYBits);
		const unsigned int uvTileOffset =
			MortonEncode2D(tx, ty, gridXBits, gridYBits) * (tileBytes / 2);
		const unsigned int uvPairIndex = MortonEncode2D(
			xInTile / 2, yInTile / 2, blockXBits - 1, blockYBits - 1);
		unsigned char* u = src + yPlaneBytes + uvTileOffset + uvPairIndex * 2;
		unsigned char* v = src + yPlaneBytes + uvTileOffset + uvPairIndex * 2 + 1;
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_NV21)
	{
		const int nv_step = width * height;
		int nv_index = (pos.y / 2) * width + (pos.x / 2) * 2;
		unsigned char* y = (src + pos.y * width + pos.x);
		unsigned char* v = (src + nv_step + nv_index);
		unsigned char* u = (src + nv_step + nv_index + 1);
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_YV12)
	{
		int nv_index = (pos.y / 2) * width / 2 + (pos.x / 2) * 2;
		unsigned char* y = (src + pos.y * width + pos.x);
		unsigned char* u = (src + width * height + nv_index);
		unsigned char* v = (src + width * height + width * height / 4 + nv_index);
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_I420)
	{
		int nv_index = (pos.y / 2) * width / 2 + (pos.x / 2) * 2;
		unsigned char* y = (src + pos.y * width + pos.x);
		unsigned char* v = (src + width * height + nv_index);
		unsigned char* u = (src + width * height + width * height / 4 + nv_index);
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_I010)
	{
		int nv_index = (pos.y / 2) * width / 2 + (pos.x / 2) * 2;
		unsigned char* y0 = (src + pos.y * width + pos.x);
		unsigned char* y1 = (src + pos.y * width + pos.x + 1);
		unsigned char* u0 = (src + width * height + nv_index);
		unsigned char* u1 = (src + width * height + nv_index + 1);
		unsigned char* v0 = (src + width * height + width * height / 4 + nv_index);
		unsigned char* v1 = (src + width * height + width * height / 4 + nv_index + 1);

		float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
		unsigned short y = value.x;
		unsigned short u = value.y;
		unsigned short v = value.z;
		y *= factor;
		u *= factor;
		v *= factor;
		*y0 = y & 0xff00;
		*y1 = y & 0xc0;
		*u0 = u & 0xff00;
		*u1 = u & 0xc0;
		*v0 = v & 0xff00;
		*v1 = v & 0xc0;
	}
	else if (yuv_format == IMAGE_FORMAT_422V)
	{
		int index = pos.y / 2;
		unsigned char* y = (src + pos.y * width + pos.x);
		unsigned char* u = (src + width * height + index * width + pos.x);
		unsigned char* v = (src + width * height + width * height / 2 + index * width + pos.x);
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_NV11)
	{
		const int nv_step = width * height;
		int nv_index = pos.y * width / 2 + (pos.x / 4) * 2;
		unsigned char* y = (src + pos.y * width + pos.x);
		unsigned char* u = (src + nv_step + nv_index);
		unsigned char* v = (src + nv_step + nv_index + 1);
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else if (yuv_format == IMAGE_FORMAT_411P)
	{
		const int nv_step = width * height;
		int nv_index = pos.y * width / 4 + (pos.x / 4);
		unsigned char* y = (src + pos.y * width + pos.x);
		unsigned char* u = (src + nv_step + nv_index);
		unsigned char* v = (src + nv_step + nv_step / 4 + nv_index);
		*y = value.x;
		*u = value.y;
		*v = value.z;
	}
	else
	{
		LOGE("not supported yuv format %d,%s", yuv_format, MapFormatToString(yuv_format).c_str());
		return -1;
	}
	return 0;
}
int GetYUVValueByFormat(unsigned char* src, unsigned int width, unsigned int height, PixValue& value, PixPos& pos, int yuv_format)
{
	LOG_CHECK_COND_RETURN(src == nullptr, -1, "src is nullptr");
	if (IsYUVFormat((ImgFormat)yuv_format) == false)
	{
		LOGE("only support YUV formats to get");
		return -1;
	}
	if (yuv_format == IMAGE_FORMAT_YUV)
	{
		int pix_stride = 3;
		value.x = *(src + (pos.y * width + pos.x) * pix_stride);
		value.y = *(src + (pos.y * width + pos.x) * pix_stride + 1);
		value.z = *(src + (pos.y * width + pos.x) * pix_stride + 2);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_AYUV)
	{
		int pix_stride = 4;
		value.x = *(src + (pos.y * width + pos.x) * pix_stride);
		value.y = *(src + (pos.y * width + pos.x) * pix_stride + 1);
		value.z = *(src + (pos.y * width + pos.x) * pix_stride + 2);
		value.a = *(src + (pos.y * width + pos.x) * pix_stride + 3);
	}
	else if (yuv_format == IMAGE_FORMAT_444P)
	{
		value.x = *(src + pos.y * width + pos.x);
		value.y = *(src + width * height + pos.y * width + pos.x);
		value.z = *(src + width * height * 2 + pos.y * width + pos.x);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_YV24)
	{
		value.x = *(src + pos.y * width + pos.x);
		value.z = *(src + width * height + pos.y * width + pos.x);
		value.y = *(src + width * height * 2 + pos.y * width + pos.x);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_YV32)
	{
		value.x = *(src + pos.y * width + pos.x);
		value.z = *(src + width * height + pos.y * width + pos.x);
		value.y = *(src + width * height * 2 + pos.y * width + pos.x);
		value.a = *(src + width * height * 3 + pos.y * width + pos.x);
	}
	else if (yuv_format == IMAGE_FORMAT_Y410)
	{
		int pix_stride = 4;
		unsigned char sa = *(src + (pos.y * width + pos.x) * pix_stride);
		unsigned char sz = *(src + (pos.y * width + pos.x) * pix_stride + 1);
		unsigned char sx = *(src + (pos.y * width + pos.x) * pix_stride + 2);
		unsigned char sy = *(src + (pos.y * width + pos.x) * pix_stride + 3);
		unsigned short a = sa, x = sx, y = sy, z = sz;
		float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
		float factor_a = (pow(2, 2) - 1) / (pow(2, 8) - 1);
		unsigned short ta = ((a & 0xc0) >> 6);
		unsigned short tv = ((a & 0x3f) << 4) + ((z & 0xf0) >> 4);
		unsigned short ty = ((z & 0x0f) << 6) + ((x & 0xfc) >> 2);
		unsigned short tu = ((x & 0x03) << 8) + y;
		value.a = ta / factor_a;
		value.x = ty / factor;
		value.y = tu / factor;
		value.z = tv / factor;
	}
	else if (yuv_format == IMAGE_FORMAT_Y416)
	{
		int pix_stride = 8;
		unsigned char x0 = *(src + (pos.y * width + pos.x) * pix_stride);
		unsigned char x1 = *(src + (pos.y * width + pos.x) * pix_stride + 1);
		unsigned char y0 = *(src + (pos.y * width + pos.x) * pix_stride + 2);
		unsigned char y1 = *(src + (pos.y * width + pos.x) * pix_stride + 3);
		unsigned char z0 = *(src + (pos.y * width + pos.x) * pix_stride + 4);
		unsigned char z1 = *(src + (pos.y * width + pos.x) * pix_stride + 5);
		unsigned char a0 = *(src + (pos.y * width + pos.x) * pix_stride + 6);
		unsigned char a1 = *(src + (pos.y * width + pos.x) * pix_stride + 7);
		float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
		value.a = ((x0 << 8) + x1) / factor;
		value.z = ((y0 << 8) + y1) / factor;
		value.x = ((z0 << 8) + z1) / factor;
		value.y = ((a0 << 8) + a1) / factor;
	}
	else if (yuv_format == IMAGE_FORMAT_YUY2)
	{
		int pix_stride = 4;
		int index = pos.x / 2;
		unsigned char y0 = *(src + (pos.y * width / 2 + index) * pix_stride);
		unsigned char u0 = *(src + (pos.y * width / 2 + index) * pix_stride + 1);
		unsigned char y1 = *(src + (pos.y * width / 2 + index) * pix_stride + 2);
		unsigned char v1 = *(src + (pos.y * width / 2 + index) * pix_stride + 3);
		if (pos.x % 2 == 0)
		{
			value.x = y0;
			value.y = u0;
			value.z = v1;
			value.a = 0xff;
		}
		else
		{
			value.x = y1;
			value.y = u0;
			value.z = v1;
			value.a = 0xff;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_VYUY)
	{
		int pix_stride = 4;
		int index = pos.x / 2;
		unsigned char v0 = *(src + (pos.y * width / 2 + index) * pix_stride);
		unsigned char y0 = *(src + (pos.y * width / 2 + index) * pix_stride + 1);
		unsigned char u1 = *(src + (pos.y * width / 2 + index) * pix_stride + 2);
		unsigned char y1 = *(src + (pos.y * width / 2 + index) * pix_stride + 3);
		if (pos.x % 2 == 0)
		{
			value.x = y0;
			value.y = u1;
			value.z = v0;
			value.a = 0xff;
		}
		else
		{
			value.x = y1;
			value.y = u1;
			value.z = v0;
			value.a = 0xff;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_YVYU)
	{
		int pix_stride = 4;
		int index = pos.x / 2;
		unsigned char y0 = *(src + (pos.y * width / 2 + index) * pix_stride);
		unsigned char v0 = *(src + (pos.y * width / 2 + index) * pix_stride + 1);
		unsigned char y1 = *(src + (pos.y * width / 2 + index) * pix_stride + 2);
		unsigned char u1 = *(src + (pos.y * width / 2 + index) * pix_stride + 3);
		if (pos.x % 2 == 0)
		{
			value.x = y0;
			value.y = u1;
			value.z = v0;
			value.a = 0xff;
		}
		else
		{
			value.x = y1;
			value.y = u1;
			value.z = v0;
			value.a = 0xff;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_P208)
	{
		int pix_stride = 2;
		int index = pos.x / 2;
		value.x = *(src + pos.y * width + pos.x);
		value.y = *(src + width * height + pos.y * width + index * pix_stride);
		value.z = *(src + width * height + pos.y * width + index * pix_stride + 1);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_422H)
	{
		int index = pos.x / 2;
		value.x = *(src + pos.y * width + pos.x);
		value.y = *(src + width * height + pos.y * width / 2 + index);
		value.z = *(src + width * height + width * height / 2 + pos.y * width / 2 + index);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_Y210)
	{
		int pix_stride = 4;
		int index = pos.x / 2;
		unsigned char tfx0 = *(src + (pos.y * width + index) * pix_stride);
		unsigned char tfx1 = *(src + (pos.y * width + index) * pix_stride + 1);
		unsigned char tfu0 = *(src + (pos.y * width + index) * pix_stride + 2);
		unsigned char tfu1 = *(src + (pos.y * width + index) * pix_stride + 3);
		unsigned char tsx0 = *(src + (pos.y * width + index) * pix_stride + 4);
		unsigned char tsx1 = *(src + (pos.y * width + index) * pix_stride + 5);
		unsigned char tsv0 = *(src + (pos.y * width + index) * pix_stride + 6);
		unsigned char tsv1 = *(src + (pos.y * width + index) * pix_stride + 7);

		unsigned short fx0 = tfx0, fx1 = tfx1, fu0 = tfu0, fu1 = tfu1, sx0 = tsx0, sx1 = tsx1, sv0 = tsv0, sv1 = tsv1;
		unsigned short y0 = (fx0 << 8) + (fx1 & 0xc0);
		unsigned short u0 = (fu0 << 8) + (fu1 & 0xc0);
		unsigned short y1 = (sx0 << 8) + (sx1 & 0xc0);
		unsigned short v1 = (sv0 << 8) + (sv1 & 0xc0);

		float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
		value.a = 0xff;
		if (pos.x % 2)
		{
			value.x = y0 / factor;
			value.y = u0 / factor;
			value.z = v1 / factor;
		}
		else
		{
			value.x = y1 / factor;
			value.y = u0 / factor;
			value.z = v1 / factor;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_Y216)
	{
		int pix_stride = 4;
		int index = pos.x / 2;
		unsigned char tfx0 = *(src + (pos.y * width + index) * pix_stride);
		unsigned char tfx1 = *(src + (pos.y * width + index) * pix_stride + 1);
		unsigned char tfu0 = *(src + (pos.y * width + index) * pix_stride + 2);
		unsigned char tfu1 = *(src + (pos.y * width + index) * pix_stride + 3);
		unsigned char tsx0 = *(src + (pos.y * width + index) * pix_stride + 4);
		unsigned char tsx1 = *(src + (pos.y * width + index) * pix_stride + 5);
		unsigned char tsv0 = *(src + (pos.y * width + index) * pix_stride + 6);
		unsigned char tsv1 = *(src + (pos.y * width + index) * pix_stride + 7);

		unsigned short fx0 = tfx0, fx1 = tfx1, fu0 = tfu0, fu1 = tfu1, sx0 = tsx0, sx1 = tsx1, sv0 = tsv0, sv1 = tsv1;
		unsigned short y0 = (fx0 << 8) + fx1;
		unsigned short u0 = (fu0 << 8) + fu1;
		unsigned short y1 = (sx0 << 8) + sx1;
		unsigned short v1 = (sv0 << 8) + sv1;

		float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
		value.a = 0xff;
		if (pos.x % 2)
		{
			value.x = y0 / factor;
			value.y = u0 / factor;
			value.z = v1 / factor;
		}
		else
		{
			value.x = y1 / factor;
			value.y = u0 / factor;
			value.z = v1 / factor;
		}
	}
	else if (yuv_format == IMAGE_FORMAT_P010)
	{

		const int nv_step = width * height;
		int nv_index = (pos.y / 2) * width + (pos.x / 2) * 2;
		unsigned short y = *((unsigned short*)src + pos.y * width + pos.x);
		unsigned short u = *((unsigned short*)src + nv_step + nv_index);
		unsigned short v = *((unsigned short*)src + nv_step + nv_index + 1);
		value.a = 0xff;
		value.x = (y & 0xff00) >> 8;
		value.y = (u & 0xff00) >> 8;
		value.z = (v & 0xff00) >> 8;
	}
	else if (yuv_format == IMAGE_FORMAT_P016)
	{
		const int nv_step = width * height;
		int nv_index = (pos.y / 2) * width + (pos.x / 2) * 2;
		unsigned short y = *((unsigned short*)src + pos.y * width + pos.x);
		unsigned short u = *((unsigned short*)src + nv_step + nv_index);
		unsigned short v = *((unsigned short*)src + nv_step + nv_index + 1);
		value.a = 0xff;
		value.x = (y & 0xff00) >> 8;
		value.y = (u & 0xff00) >> 8;
		value.z = (v & 0xff00) >> 8;
	}
	else if (yuv_format == IMAGE_FORMAT_NV12)
	{
		const int nv_step = width * height;
		int nv_index = (pos.y / 2) * width + (pos.x / 2) * 2;
		value.x = *(src + pos.y * width + pos.x);
		value.y = *(src + nv_step + nv_index);
		value.z = *(src + nv_step + nv_index + 1);
		value.a = 0xff;
	}
	else if (IsTiledFormat(yuv_format))
	{
		int bw = 0, bh = 0;
		if (!GetTiledBlockSize(yuv_format, bw, bh))
		{
			LOGE("unsupported NV12 Tiled format %d", yuv_format);
			return -1;
		}
		const bool padded = IsTiledPaddedFormat(yuv_format);
		if (!padded && ((width % bw) != 0 || (height % bh) != 0))
		{
			LOGE("NV12 Tiled %d requires width/height divisible by %d/%d", yuv_format, bw, bh);
			return -1;
		}
		const unsigned int tilesX = (width + bw - 1) / bw;
		const unsigned int tilesY = (height + bh - 1) / bh;
		const unsigned int allocX = NextPow2(tilesX);
		const unsigned int allocY = NextPow2(tilesY);
		const int gridXBits = CountPow2Bits(allocX);
		const int gridYBits = CountPow2Bits(allocY);
		const int blockXBits = CountPow2Bits((unsigned int)bw);
		const int blockYBits = CountPow2Bits((unsigned int)bh);
		const unsigned int tx = pos.x / bw;
		const unsigned int ty = pos.y / bh;
		const unsigned int xInTile = pos.x % bw;
		const unsigned int yInTile = pos.y % bh;
		const unsigned int tileBytes = (unsigned int)bw * bh;
		const unsigned int yPlaneBytes = allocX * allocY * tileBytes;
		const unsigned int yTileOffset =
			MortonEncode2D(tx, ty, gridXBits, gridYBits) * tileBytes;
		value.x = *(src + yTileOffset +
			MortonEncode2D(xInTile, yInTile, blockXBits, blockYBits));
		const unsigned int uvTileOffset =
			MortonEncode2D(tx, ty, gridXBits, gridYBits) * (tileBytes / 2);
		const unsigned int uvPairIndex = MortonEncode2D(
			xInTile / 2, yInTile / 2, blockXBits - 1, blockYBits - 1);
		value.y = *(src + yPlaneBytes + uvTileOffset + uvPairIndex * 2);
		value.z = *(src + yPlaneBytes + uvTileOffset + uvPairIndex * 2 + 1);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_NV21)
	{
		const int nv_step = width * height;
		int nv_index = (pos.y / 2) * width + (pos.x / 2) * 2;
		value.x = *(src + pos.y * width + pos.x);
		value.z = *(src + nv_step + nv_index);
		value.y = *(src + nv_step + nv_index + 1);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_YV12)
	{
		int nv_index = (pos.y / 2) * width / 2 + (pos.x / 2) * 2;
		value.x = *(src + pos.y * width + pos.x);
		value.z = *(src + width * height + nv_index);
		value.y = *(src + width * height + width * height / 4 + nv_index);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_I420)
	{
		int nv_index = (pos.y / 2) * width / 2 + (pos.x / 2) * 2;
		value.x = *(src + pos.y * width + pos.x);
		value.y = *(src + width * height + nv_index);
		value.z = *(src + width * height + width * height / 4 + nv_index);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_I010)
	{
		int nv_index = (pos.y / 2) * width / 2 + (pos.x / 2) * 2;
		unsigned char tfy0 = *(src + pos.y * width + pos.x);
		unsigned char tfy1 = *(src + pos.y * width + pos.x + 1);

		unsigned char tfu0 = *(src + width * height + nv_index);
		unsigned char tfu1 = *(src + width * height + nv_index + 1);

		unsigned char tfv0 = *(src + width * height + width * height / 4 + nv_index);
		unsigned char tfv1 = *(src + width * height + width * height / 4 + nv_index + 1);
		unsigned short fy0 = tfy0, fy1 = tfy1, fu0 = tfu0, fu1 = tfu1, fv0 = tfv0, fv1 = tfv1;
		unsigned short y0 = (fy0 << 8) + fy1;
		unsigned short u0 = (fu0 << 8) + fu1;
		unsigned short v0 = (fv0 << 8) + fv1;
		float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
		value.x = y0 / factor;
		value.y = u0 / factor;
		value.z = v0 / factor;
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_422V)
	{
		int index = pos.y / 2;
		value.x = *(src + pos.y * width + pos.x);
		value.y = *(src + width * height + index * width + pos.x);
		value.z = *(src + width * height + width * height / 2 + index * width + pos.x);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_NV11)
	{
		const int nv_step = width * height;
		int nv_index = pos.y * width / 2 + (pos.x / 4) * 2;
		value.x = *(src + pos.y * width + pos.x);
		value.y = *(src + nv_step + nv_index);
		value.z = *(src + nv_step + nv_index + 1);
		value.a = 0xff;
	}
	else if (yuv_format == IMAGE_FORMAT_411P)
	{
		const int nv_step = width * height;
		int nv_index = pos.y * width / 4 + (pos.x / 4);
		value.x = *(src + pos.y * width + pos.x);
		value.y = *(src + nv_step + nv_index);
		value.z = *(src + nv_step + nv_step / 4 + nv_index);
		value.a = 0xff;
	}
	else
	{
		LOGE("not supported yuv format %d,%s", yuv_format, MapFormatToString(yuv_format).c_str());
		return -1;
	}
	return 0;
}