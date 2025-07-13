#include <map>
#include <vector>
#include <math.h>
#include <assert.h>
#include <malloc.h>
#include <string.h>

#include "log.h"
#include "imageutils.h"

int getRGBValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int rgb_format)
{
    if (isRGBFormat((ImgFormat)rgb_format) == false)
    {
        LOGE("only support RGB formats to get");
        return -1;
    }
    if (rgb_format == IMAGE_FORMAT_RGBA || rgb_format == IMAGE_FORMAT_RGBX)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr);
        p_value.y = *(pix_ptr + 1);
        p_value.z = *(pix_ptr + 2);
        p_value.a = *(pix_ptr + 3);
    }
    else if (rgb_format == IMAGE_FORMAT_RGB24)
    {
        int pix_stride = 3;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr);
        p_value.y = *(pix_ptr + 1);
        p_value.z = *(pix_ptr + 2);
        p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_BGR24)
    {
        int pix_stride = 3;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr + 2);
        p_value.y = *(pix_ptr + 1);
        p_value.z = *(pix_ptr);
        p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_BGRA || rgb_format == IMAGE_FORMAT_BGRX)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr + 2);
        p_value.y = *(pix_ptr + 1);
        p_value.z = *(pix_ptr);
        p_value.a = *(pix_ptr + 3);
    }
    else if (rgb_format == IMAGE_FORMAT_ABGR || rgb_format == IMAGE_FORMAT_XBGR)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr + 3);
        p_value.y = *(pix_ptr + 2);
        p_value.z = *(pix_ptr + 1);
        p_value.a = *(pix_ptr);
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB || rgb_format == IMAGE_FORMAT_XRGB)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        p_value.x = *(pix_ptr + 1);
        p_value.y = *(pix_ptr + 2);
        p_value.z = *(pix_ptr + 3);
        p_value.a = *(pix_ptr);
    }
    else if (rgb_format == IMAGE_FORMAT_RGBP)
    {
        unsigned char *pix_ptr_r = src + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_g = pix_ptr_r + width * height + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_b = pix_ptr_g + width * height * 2 + p_pos.y * width + p_pos.x;
        p_value.x = *pix_ptr_r;
        p_value.y = *pix_ptr_g;
        p_value.z = *pix_ptr_b;
    }
    else if (rgb_format == IMAGE_FORMAT_BGRP)
    {
        unsigned char *pix_ptr_b = src + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_g = pix_ptr_b + width * height + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_r = pix_ptr_g + width * height * 2 + p_pos.y * width + p_pos.x;
        p_value.x = *pix_ptr_r;
        p_value.y = *pix_ptr_g;
        p_value.z = *pix_ptr_b;
    }
    else if (rgb_format == IMAGE_FORMAT_AR30)
    {
        float factor_xyz = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        float factor_a = (pow(2, 2) - 1) / (pow(2, 8) - 1);
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char sa = *pix_ptr;
        unsigned char sr = *(pix_ptr + 1);
        unsigned char sg = *(pix_ptr + 2);
        unsigned char sb = *(pix_ptr + 3);
        unsigned short a = sa, r = sr, g = sg, b = sb;
        unsigned short ta = (a & 0xc0) >> 6;
        unsigned short tr = ((a & 0x3f) << 4) + ((r & 0xf0) >> 4);
        unsigned short tg = ((r & 0x0f) << 6) + ((g & 0xfc) >> 2);
        unsigned short tb = ((g & 0x03) << 8) + b;
        p_value.x = tr / factor_xyz;
        p_value.y = tg / factor_xyz;
        p_value.z = tb / factor_xyz;
        p_value.a = ta / factor_a;
    }
    else if (rgb_format == IMAGE_FORMAT_AB30)
    {
        float factor_xyz = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        float factor_a = (pow(2, 2) - 1) / (pow(2, 8) - 1);
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char sa = *pix_ptr;
        unsigned char sb = *(pix_ptr + 1);
        unsigned char sg = *(pix_ptr + 2);
        unsigned char sr = *(pix_ptr + 3);
        unsigned short a = sa, r = sr, g = sg, b = sb;
        unsigned short ta = (a & 0xc0) >> 6;
        unsigned short tb = ((a & 0x3f) << 4) + ((b & 0xf0) >> 4);
        unsigned short tg = ((b & 0x0f) << 6) + ((g & 0xfc) >> 2);
        unsigned short tr = ((g & 0x03) << 8) + r;
        p_value.x = tr / factor_xyz;
        p_value.y = tg / factor_xyz;
        p_value.z = tb / factor_xyz;
        p_value.a = ta / factor_a;
    }
    else if (rgb_format == IMAGE_FORMAT_RGB565)
    {
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char pix_ptr_f = *pix_ptr;
        unsigned char pix_ptr_s = *(pix_ptr + 1);
        unsigned short f = pix_ptr_f, s = pix_ptr_s;
        // rgb565 store in mem in little endian order
        unsigned short tr = ((s & 0xf8) >> 3);
        unsigned short tg = ((s & 0x07) << 3) + ((f & 0xe0) >> 5);
        unsigned short tb = f & 0x1f;
        // rgb565 to rgb24 need compensate low bits
        p_value.x = tr << 3 | (tr >> 2);
        p_value.y = tg << 2 | (tg >> 4);
        p_value.z = tb << 3 | (tb >> 2);
        p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_BGR565)
    {
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char pix_ptr_f = *pix_ptr;
        unsigned char pix_ptr_s = *(pix_ptr + 1);
        unsigned short f = pix_ptr_f, s = pix_ptr_s;
        // rgb565 store in mem in little endian order
        unsigned short tb = ((s & 0xf8) >> 3);
        unsigned short tg = ((s & 0x07) << 3) + ((s & 0xe0) >> 5);
        unsigned short tr = f & 0x1f;
        // bgr565 to rgb24 need compensate low bits
        p_value.x = tr << 3 | (tr >> 2);
        p_value.y = tg << 2 | (tg >> 4);
        p_value.z = tb << 3 | (tb >> 2);
        p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_A1RGB5 || rgb_format == IMAGE_FORMAT_X1RGB5)
    {
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char pix_ptr_f = *pix_ptr;
        unsigned char pix_ptr_s = *(pix_ptr + 1);
        unsigned short f = pix_ptr_f, s = pix_ptr_s;
        // rgb565 store in mem in little endian order
        unsigned short ta = (f & 0x01);
        unsigned short tr = ((f & 0x3e) >> 1);
        unsigned short tg = ((f & 0xc0) >> 6) + ((s & 0x07) << 2);
        unsigned short tb = f & 0x1f;
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = tr << 3 | (tr >> 2);
        p_value.y = tg << 3 | (tg >> 2);
        p_value.z = tb << 3 | (tb >> 2);
        if (rgb_format == IMAGE_FORMAT_A1RGB5)
            p_value.a = ta == 0 ? 0 : 0xff;
        else
            p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB4 || rgb_format == IMAGE_FORMAT_XRGB4)
    {
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char pix_ptr_f = *pix_ptr;
        unsigned char pix_ptr_s = *(pix_ptr + 1);
        unsigned short f = pix_ptr_f, s = pix_ptr_s;
        // rgb565 store in mem in little endian order
        unsigned short ta = (f & 0x0f);
        unsigned short tr = ((f & 0xf0) >> 4);
        unsigned short tg = ((s & 0x0f));
        unsigned short tb = ((s & 0xf0) >> 4);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr << 4) | (tr);
        p_value.y = (tg << 4) | (tg);
        p_value.z = (tb << 4) | (tb);
        if (rgb_format == IMAGE_FORMAT_ARGB4)
            p_value.a = ((ta << 4) | ta);
        else
            p_value.a = 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB64)
    {
        int pix_stride = 8;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        // rgb565 store in mem in little endian order
        unsigned short ta = *pix_ptr;
        unsigned short tr = *(pix_ptr + 2);
        unsigned short tg = *(pix_ptr + 4);
        unsigned short tb = *(pix_ptr + 6);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr >> 8);
        p_value.y = (tg >> 8);
        p_value.z = (tb >> 8);
        p_value.a = ta >> 8;
    }
    else if (rgb_format == IMAGE_FORMAT_ABGR64)
    {
        int pix_stride = 8;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        // rgb565 store in mem in little endian order
        unsigned short ta = *pix_ptr;
        unsigned short tb = *(pix_ptr + 2);
        unsigned short tg = *(pix_ptr + 4);
        unsigned short tr = *(pix_ptr + 6);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr >> 8);
        p_value.y = (tg >> 8);
        p_value.z = (tb >> 8);
        p_value.a = ta >> 8;
    }
    else
    {
        LOGE("not supported rgb format %d,%s", rgb_format, mapFormatToString(rgb_format).c_str());
        return -1;
    }
    return 0;
}

int setRGBValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int rgb_format)
{
    if (isRGBFormat((ImgFormat)rgb_format) == false)
    {
        LOGE("only support RGB formats to set");
        return -1;
    }
    if (rgb_format == IMAGE_FORMAT_RGBA || rgb_format == IMAGE_FORMAT_RGBX)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr) = p_value.x;
        *(pix_ptr + 1) = p_value.y;
        *(pix_ptr + 2) = p_value.z;
        *(pix_ptr + 3) = p_value.a;
    }
    else if (rgb_format == IMAGE_FORMAT_RGB24)
    {
        int pix_stride = 3;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr) = p_value.x;
        *(pix_ptr + 1) = p_value.y;
        *(pix_ptr + 2) = p_value.z;
    }
    else if (rgb_format == IMAGE_FORMAT_BGR24)
    {
        int pix_stride = 3;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr + 2) = p_value.x;
        *(pix_ptr + 1) = p_value.y;
        *(pix_ptr) = p_value.z;
    }
    else if (rgb_format == IMAGE_FORMAT_BGRA || rgb_format == IMAGE_FORMAT_BGRX)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr + 2) = p_value.x;
        *(pix_ptr + 1) = p_value.y;
        *(pix_ptr) = p_value.z;
        *(pix_ptr + 3) = p_value.a;
    }
    else if (rgb_format == IMAGE_FORMAT_ABGR || rgb_format == IMAGE_FORMAT_XBGR)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr + 3) = p_value.x;
        *(pix_ptr + 2) = p_value.y;
        *(pix_ptr + 1) = p_value.z;
        *(pix_ptr) = p_value.a;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB || rgb_format == IMAGE_FORMAT_XRGB)
    {
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        *(pix_ptr + 1) = p_value.x;
        *(pix_ptr + 2) = p_value.y;
        *(pix_ptr + 3) = p_value.z;
        *(pix_ptr) = p_value.a;
    }
    else if (rgb_format == IMAGE_FORMAT_RGBP)
    {
        unsigned char *pix_ptr_r = src + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_g = pix_ptr_r + width * height + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_b = pix_ptr_g + width * height * 2 + p_pos.y * width + p_pos.x;
        *pix_ptr_r = p_value.x;
        *pix_ptr_g = p_value.y;
        *pix_ptr_b = p_value.z;
    }
    else if (rgb_format == IMAGE_FORMAT_BGRP)
    {
        unsigned char *pix_ptr_b = src + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_g = pix_ptr_b + width * height + p_pos.y * width + p_pos.x;
        unsigned char *pix_ptr_r = pix_ptr_g + width * height * 2 + p_pos.y * width + p_pos.x;
        *pix_ptr_r = p_value.x;
        *pix_ptr_g = p_value.y;
        *pix_ptr_b = p_value.z;
    }
    else if (rgb_format == IMAGE_FORMAT_AR30)
    {
        float factor_xyz = (pow(2, 8) - 1) / (pow(2, 10) - 1);
        float factor_a = (pow(2, 8) - 1) / (pow(2, 2) - 1);
        unsigned short tr = p_value.x / factor_xyz;
        unsigned short tg = p_value.y / factor_xyz;
        unsigned short tb = p_value.z / factor_xyz;
        unsigned short ta = p_value.a / factor_a;
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_a = pix_ptr;
        unsigned char *pix_ptr_r = pix_ptr + 1;
        unsigned char *pix_ptr_g = pix_ptr + 2;
        unsigned char *pix_ptr_b = pix_ptr + 3;
        *pix_ptr_a = ((ta & 0x03) << 6) + ((tr & 0x3f0) >> 4);
        *pix_ptr_r = ((tr & 0x0f) << 4) + ((tg & 0x3c0) >> 6);
        *pix_ptr_g = ((tg & 0x3f) >> 2) + ((tb & 0x300) >> 8);
        *pix_ptr_b = tb & 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_AB30)
    {
        float factor_xyz = (pow(2, 8) - 1) / (pow(2, 10) - 1);
        float factor_a = (pow(2, 8) - 1) / (pow(2, 2) - 1);
        unsigned short tr = p_value.x / factor_xyz;
        unsigned short tg = p_value.y / factor_xyz;
        unsigned short tb = p_value.z / factor_xyz;
        unsigned short ta = p_value.a / factor_a;
        int pix_stride = 4;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_a = pix_ptr;
        unsigned char *pix_ptr_r = pix_ptr + 1;
        unsigned char *pix_ptr_g = pix_ptr + 2;
        unsigned char *pix_ptr_b = pix_ptr + 3;
        *pix_ptr_a = ((ta & 0x03) << 6) + ((tb & 0x3f0) >> 4);
        *pix_ptr_b = ((tb & 0x0f) << 4) + ((tg & 0x3c0) >> 6);
        *pix_ptr_g = ((tg & 0x3f) >> 2) + ((tr & 0x300) >> 8);
        *pix_ptr_r = tr & 0xff;
    }
    else if (rgb_format == IMAGE_FORMAT_RGB565)
    {
        unsigned char tr = p_value.x >> 3;
        unsigned char tg = p_value.y >> 2;
        unsigned char tb = p_value.z >> 3;
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_f = pix_ptr;
        unsigned char *pix_ptr_s = pix_ptr + 1;
        *pix_ptr_s = ((tr & 0x1f) << 3) + ((tg & 0x38) >> 3);
        *pix_ptr_f = ((tg & 0x07) << 5) + (tb & 0x1f);
    }
    else if (rgb_format == IMAGE_FORMAT_BGR565)
    {
        unsigned char tr = p_value.x >> 3;
        unsigned char tg = p_value.y >> 2;
        unsigned char tb = p_value.z >> 3;
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_f = pix_ptr;
        unsigned char *pix_ptr_s = pix_ptr + 1;
        *pix_ptr_s = ((tb & 0x1f) << 3) + ((tg & 0x38) >> 3);
        *pix_ptr_f = ((tg & 0x07) << 5) + (tr & 0x1f);
    }

    else if (rgb_format == IMAGE_FORMAT_A1RGB5 || rgb_format == IMAGE_FORMAT_X1RGB5)
    {
        unsigned char ta = (p_value.a == 0xff ? 1 : 0);
        unsigned char tr = p_value.x >> 3;
        unsigned char tg = p_value.y >> 3;
        unsigned char tb = p_value.z >> 3;
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_f = pix_ptr;
        unsigned char *pix_ptr_s = pix_ptr + 1;
        *pix_ptr_s = ((tb & 0x1f) << 3) + ((tg & 0x1c) >> 2);
        *pix_ptr_f = ((tg & 0x03) << 6) + ((tr & 0x1f) << 1) + ta;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB4 || rgb_format == IMAGE_FORMAT_XRGB4)
    {
        unsigned char ta = p_value.x >> 4;
        unsigned char tr = p_value.x >> 4;
        unsigned char tg = p_value.y >> 4;
        unsigned char tb = p_value.z >> 4;
        int pix_stride = 2;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        unsigned char *pix_ptr_f = pix_ptr;
        unsigned char *pix_ptr_s = pix_ptr + 1;
        *pix_ptr_s = (tb << 4) + (tg);
        *pix_ptr_f = (tr << 4) + ta;
    }
    else if (rgb_format == IMAGE_FORMAT_ARGB64)
    {
        int pix_stride = 8;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        // rgb565 store in mem in little endian order
        unsigned short ta = *pix_ptr;
        unsigned short tr = *(pix_ptr + 2);
        unsigned short tg = *(pix_ptr + 4);
        unsigned short tb = *(pix_ptr + 6);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr >> 8);
        p_value.y = (tg >> 8);
        p_value.z = (tb >> 8);
        p_value.a = ta >> 8;
    }
    else if (rgb_format == IMAGE_FORMAT_ABGR64)
    {
        int pix_stride = 8;
        unsigned char *pix_ptr = src + (p_pos.y * width + p_pos.x) * pix_stride;
        // rgb565 store in mem in little endian order
        unsigned short ta = *pix_ptr;
        unsigned short tb = *(pix_ptr + 2);
        unsigned short tg = *(pix_ptr + 4);
        unsigned short tr = *(pix_ptr + 6);
        // a1rgb555 to rgb24 need compensate low bits
        p_value.x = (tr >> 8);
        p_value.y = (tg >> 8);
        p_value.z = (tb >> 8);
        p_value.a = ta >> 8;
    }
    else
    {
        LOGE("not supported rgb format %d,%s", rgb_format, mapFormatToString(rgb_format).c_str());
        return -1;
    }
    return 0;
}