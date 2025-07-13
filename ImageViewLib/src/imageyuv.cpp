#include <map>
#include <vector>
#include <math.h>
#include <assert.h>
#include <malloc.h>
#include <string.h>

#include "log.h"
#include "imageutils.h"

int setYUVValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int yuv_format)
{
    if (isYUVFormat((ImgFormat)yuv_format) == false)
    {
        LOGE("only support YUV formats to set");
        return -1;
    }
    if (yuv_format == IMAGE_FORMAT_YUV)
    {
        int pix_stride = 3;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride) = p_value.x;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = p_value.y;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2) = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_AYUV)
    {
        int pix_stride = 4;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride) = p_value.a;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = p_value.x;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2) = p_value.y;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3) = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_YUY2)
    {
        int pix_stride = 2;
        if (p_pos.x % 2)
        {
            *(src + (p_pos.y * width + p_pos.x) * pix_stride) = p_value.x;
            *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = p_value.y;
        }
        else
        {
            *(src + (p_pos.y * width + p_pos.x) * pix_stride) = p_value.x;
            *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = p_value.z;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_444P)
    {
        *(src + p_pos.y * width + p_pos.x) = p_value.x;
        *(src + width * height + p_pos.y * width + p_pos.x) = p_value.y;
        *(src + width * height * 2 + p_pos.y * width + p_pos.x) = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_YV24)
    {
        *(src + p_pos.y * width + p_pos.x) = p_value.x;
        *(src + width * height + p_pos.y * width + p_pos.x) = p_value.z;
        *(src + width * height * 2 + p_pos.y * width + p_pos.x) = p_value.y;
    }
    else if (yuv_format == IMAGE_FORMAT_YV32)
    {
        *(src + p_pos.y * width + p_pos.x) = p_value.x;
        *(src + width * height + p_pos.y * width + p_pos.x) = p_value.z;
        *(src + width * height * 2 + p_pos.y * width + p_pos.x) = p_value.y;
        *(src + width * height * 3 + p_pos.y * width + p_pos.x) = p_value.a;
    }
    else if (yuv_format == IMAGE_FORMAT_Y410)
    {
        int pix_stride = 4;
        float factor = (pow(2, 8) - 1) / (pow(2, 10) - 1);
        float factor_a = (pow(2, 8) - 1) / (pow(2, 2) - 1);
        unsigned short sa = p_value.a / factor_a;
        unsigned short sz = p_value.z / factor;
        unsigned short sx = p_value.x / factor;
        unsigned short sy = p_value.y / factor;

        unsigned char a = (sa << 6) + ((sz & 0x3f0) >> 4);
        unsigned char z = ((sz & 0x0f) << 4) + ((sx & 0x3c) >> 6);
        unsigned char x = ((sx & 0x3f) << 2) + ((sy & 0x300) >> 8);
        unsigned char y = sy & 0xff;

        *(src + (p_pos.y * width + p_pos.x) * pix_stride) = a;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = z;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2) = x;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3) = y;
    }
    else if (yuv_format == IMAGE_FORMAT_Y416)
    {
        int pix_stride = 8;
        float factor = (pow(2, 8) - 1) / (pow(2, 16) - 1);
        unsigned short a = p_value.a / factor;
        unsigned short z = p_value.z / factor;
        unsigned short x = p_value.x / factor;
        unsigned short y = p_value.y / factor;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride) = a & 0xff00;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1) = a & 0xff;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2) = z & 0xff00;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3) = z & 0xff;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 4) = x & 0xff00;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 5) = x & 0xff;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 6) = y & 0xff00;
        *(src + (p_pos.y * width + p_pos.x) * pix_stride + 7) = y & 0xff;
    }

    else if (yuv_format == IMAGE_FORMAT_YUY2)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char *y0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *u0 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *y1 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *v1 = (src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.y % 2 == 0)
        {
            *y0 = p_value.x;
            *u0 = p_value.y;
        }
        else
        {
            *y1 = p_value.x;
            *v1 = p_value.z;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_VYUY)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char *v0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *y0 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *u1 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *y1 = (src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            *y0 = p_value.x;
            *v0 = p_value.z;
        }
        else
        {
            *y1 = p_value.x;
            *u1 = p_value.y;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_YVYU)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char *y0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *v0 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *y1 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *u1 = (src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            *y0 = p_value.x;
            *v0 = p_value.z;
        }
        else
        {
            *y1 = p_value.x;
            *u1 = p_value.y;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_P208)
    {
        int pix_stride = 2;
        int index = p_pos.x / 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.y);
        unsigned char *u = (src + width * height + p_pos.y * width + index * pix_stride);
        unsigned char *v = (src + width * height + p_pos.y * width + index * pix_stride + 1);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_422H)
    {
        int index = p_pos.x / 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + width * height + p_pos.y * width / 2 + index);
        unsigned char *v = (src + width * height + width * height / 2 + p_pos.y * width / 2 + index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_Y210)
    {
        int pix_stride = 2;
        int index = p_pos.x / 2;
        unsigned char *tfx0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *tfx1 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *tfy0 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *tfy1 = (src + (p_pos.y * width + index) * pix_stride + 3);

        float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
        y *= factor;
        u *= factor;
        v *= factor;
        if (p_pos.x % 2)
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
        int index = p_pos.x / 2;
        unsigned char *tfx0 = (src + (p_pos.y * width + index) * pix_stride);
        unsigned char *tfx1 = (src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char *tfy0 = (src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char *tfy1 = (src + (p_pos.y * width + index) * pix_stride + 3);

        float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
        y *= factor;
        u *= factor;
        v *= factor;
        if (p_pos.x % 2)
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
    else if (yuv_format == IMAGE_FORMAT_422H)
    {
        int index = p_pos.x / 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + width * height + p_pos.x * width + index);
        unsigned char *v = (src + width * height + width * height / 2 + p_pos.y * width + index);
        if (p_pos.x % 2)
        {
            *y = p_value.x;
            *u = p_value.y;
        }
        else
        {
            *y = p_value.x;
            *v = p_value.z;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_P010)
    {

        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned short *y_p = ((unsigned short *)src + p_pos.y * width + p_pos.x);
        unsigned short *u_p = ((unsigned short *)src + nv_step + nv_index);
        unsigned short *v_p = ((unsigned short *)src + nv_step + nv_index + 1);

        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
        *y_p = (y << 8) | ((y & 0xc0) >> 6);
        *u_p = (u << 8) | ((u & 0xc0) >> 6);
        *v_p = (v << 8) | ((v & 0xc0) >> 6);
    }
    else if (yuv_format == IMAGE_FORMAT_P016)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned short *y_p = ((unsigned short *)src + p_pos.y * width + p_pos.x);
        unsigned short *u_p = ((unsigned short *)src + nv_step + nv_index);
        unsigned short *v_p = ((unsigned short *)src + nv_step + nv_index + 1);
        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
        *y_p = (y << 8) | ((y & 0xc0) >> 6);
        *u_p = (u << 8) | ((u & 0xc0) >> 6);
        *v_p = (v << 8) | ((v & 0xc0) >> 6);
    }
    else if (yuv_format == IMAGE_FORMAT_NV12)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + nv_step + nv_index);
        unsigned char *v = (src + nv_step + nv_index + 1);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_NV21)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *v = (src + nv_step + nv_index);
        unsigned char *u = (src + nv_step + nv_index + 1);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_YV12)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + width * height + nv_index);
        unsigned char *v = (src + width * height + width * height / 4 + nv_index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_I420)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *v = (src + width * height + nv_index);
        unsigned char *u = (src + width * height + width * height / 4 + nv_index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_I010)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        unsigned char *y0 = (src + p_pos.y * width + p_pos.x);
        unsigned char *y1 = (src + p_pos.y * width + p_pos.x + 1);
        unsigned char *u0 = (src + width * height + nv_index);
        unsigned char *u1 = (src + width * height + nv_index + 1);
        unsigned char *v0 = (src + width * height + width * height / 4 + nv_index);
        unsigned char *v1 = (src + width * height + width * height / 4 + nv_index + 1);

        float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
        unsigned short y = p_value.x;
        unsigned short u = p_value.y;
        unsigned short v = p_value.z;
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
        int index = p_pos.y / 4;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + width * height + index * width + index);
        unsigned char *v = (src + width * height + width * height / 2 + index * width + index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_NV11)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width / 2 + (p_pos.x / 4) * 2;
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + nv_step + nv_index);
        unsigned char *v = (src + nv_step + nv_index + 1);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else if (yuv_format == IMAGE_FORMAT_411P)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width / 4 + (p_pos.x / 4);
        unsigned char *y = (src + p_pos.y * width + p_pos.x);
        unsigned char *u = (src + nv_step + nv_index);
        unsigned char *v = (src + nv_step + nv_step / 4 + nv_index);
        *y = p_value.x;
        *u = p_value.y;
        *v = p_value.z;
    }
    else
    {
        LOGE("not supported yuv format %d,%s", yuv_format, mapFormatToString(yuv_format).c_str());
        return -1;
    }
    return 0;
}
int getYUVValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int yuv_format)
{
    LOG_CHECK_COND_RETURN(src == nullptr, -1, "src is nullptr");
    if (isYUVFormat((ImgFormat)yuv_format) == false)
    {
        LOGE("only support YUV formats to get");
        return -1;
    }
    if (yuv_format == IMAGE_FORMAT_YUV)
    {
        int pix_stride = 3;
        p_value.x = *(src + (p_pos.y * width + p_pos.x) * pix_stride);
        p_value.y = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1);
        p_value.z = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_AYUV)
    {
        int pix_stride = 4;
        p_value.x = *(src + (p_pos.y * width + p_pos.x) * pix_stride);
        p_value.y = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1);
        p_value.z = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2);
        p_value.a = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3);
    }
    else if (yuv_format == IMAGE_FORMAT_444P)
    {
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height * 2 + p_pos.y * width + p_pos.x);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_YV24)
    {
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height * 2 + p_pos.y * width + p_pos.x);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_YV32)
    {
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height * 2 + p_pos.y * width + p_pos.x);
        p_value.a = *(src + width * height * 3 + p_pos.y * width + p_pos.x);
    }
    else if (yuv_format == IMAGE_FORMAT_Y410)
    {
        int pix_stride = 4;
        unsigned char sa = *(src + (p_pos.y * width + p_pos.x) * pix_stride);
        unsigned char sz = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1);
        unsigned char sx = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2);
        unsigned char sy = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3);
        unsigned short a = sa, x = sx, y = sy, z = sz;
        float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        float factor_a = (pow(2, 2) - 1) / (pow(2, 8) - 1);
        unsigned short ta = ((a & 0xc0) >> 6);
        unsigned short tv = ((a & 0x3f) << 4) + ((z & 0xf0) >> 4);
        unsigned short ty = ((z & 0x0f) << 6) + ((x & 0xfc) >> 2);
        unsigned short tu = ((x & 0x03) << 8) + y;
        p_value.a = ta / factor_a;
        p_value.x = ty / factor;
        p_value.y = tu / factor;
        p_value.z = tv / factor;
    }
    else if (yuv_format == IMAGE_FORMAT_Y416)
    {
        int pix_stride = 8;
        unsigned char x0 = *(src + (p_pos.y * width + p_pos.x) * pix_stride);
        unsigned char x1 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 1);
        unsigned char y0 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 2);
        unsigned char y1 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 3);
        unsigned char z0 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 4);
        unsigned char z1 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 5);
        unsigned char a0 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 6);
        unsigned char a1 = *(src + (p_pos.y * width + p_pos.x) * pix_stride + 7);
        float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
        p_value.a = ((x0 << 8) + x1) / factor;
        p_value.z = ((y0 << 8) + y1) / factor;
        p_value.x = ((z0 << 8) + z1) / factor;
        p_value.y = ((a0 << 8) + a1) / factor;
    }
    else if (yuv_format == IMAGE_FORMAT_YUY2)
    {
        int pix_stride = 2;
        int index = p_pos.x / 2;
        unsigned char y0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char u0 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char y1 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char v1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            p_value.x = y0;
            p_value.y = u0;
            p_value.z = v1;
            p_value.a = 0xff;
        }
        else
        {
            p_value.x = y1;
            p_value.y = u0;
            p_value.z = v1;
            p_value.a = 0xff;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_VYUY)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char v0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char y0 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char u1 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char y1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            p_value.x = y0;
            p_value.y = u1;
            p_value.z = v0;
            p_value.a = 0xff;
        }
        else
        {
            p_value.x = y1;
            p_value.y = u1;
            p_value.z = v0;
            p_value.a = 0xff;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_YVYU)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char y0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char v0 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char y1 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char u1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        if (p_pos.x % 2 == 0)
        {
            p_value.x = y0;
            p_value.y = u1;
            p_value.z = v0;
            p_value.a = 0xff;
        }
        else
        {
            p_value.x = y1;
            p_value.y = u1;
            p_value.z = v0;
            p_value.a = 0xff;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_P208)
    {
        int pix_stride = 2;
        int index = p_pos.x / 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height + p_pos.y * width + index * pix_stride);
        p_value.z = *(src + width * height + p_pos.y * width + index * pix_stride + 1);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_422H)
    {
        int index = p_pos.x / 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height + p_pos.y * width + index);
        p_value.z = *(src + width * height + p_pos.y * width + index);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_Y210)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char tfx0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char tfx1 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char tfu0 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char tfu1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        unsigned char tsx0 = *(src + (p_pos.y * width + index) * pix_stride + 4);
        unsigned char tsx1 = *(src + (p_pos.y * width + index) * pix_stride + 5);
        unsigned char tsv0 = *(src + (p_pos.y * width + index) * pix_stride + 6);
        unsigned char tsv1 = *(src + (p_pos.y * width + index) * pix_stride + 7);

        unsigned short fx0 = tfx0, fx1 = tfx1, fu0 = tfu0, fu1 = tfu1, sx0 = tsx0, sx1 = tsx1, sv0 = tsv0, sv1 = tsv1;
        unsigned short y0 = (fx0 << 8) + (fx1 & 0xc0);
        unsigned short u0 = (fu0 << 8) + (fu1 & 0xc0);
        unsigned short y1 = (sx0 << 8) + (sx1 & 0xc0);
        unsigned short v1 = (sv0 << 8) + (sv1 & 0xc0);

        float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        p_value.a = 0xff;
        if (p_pos.x % 2)
        {
            p_value.x = y0 / factor;
            p_value.y = u0 / factor;
            p_value.z = v1 / factor;
        }
        else
        {
            p_value.x = y1 / factor;
            p_value.y = u0 / factor;
            p_value.z = v1 / factor;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_Y216)
    {
        int pix_stride = 4;
        int index = p_pos.x / 2;
        unsigned char tfx0 = *(src + (p_pos.y * width + index) * pix_stride);
        unsigned char tfx1 = *(src + (p_pos.y * width + index) * pix_stride + 1);
        unsigned char tfu0 = *(src + (p_pos.y * width + index) * pix_stride + 2);
        unsigned char tfu1 = *(src + (p_pos.y * width + index) * pix_stride + 3);
        unsigned char tsx0 = *(src + (p_pos.y * width + index) * pix_stride + 4);
        unsigned char tsx1 = *(src + (p_pos.y * width + index) * pix_stride + 5);
        unsigned char tsv0 = *(src + (p_pos.y * width + index) * pix_stride + 6);
        unsigned char tsv1 = *(src + (p_pos.y * width + index) * pix_stride + 7);

        unsigned short fx0 = tfx0, fx1 = tfx1, fu0 = tfu0, fu1 = tfu1, sx0 = tsx0, sx1 = tsx1, sv0 = tsv0, sv1 = tsv1;
        unsigned short y0 = (fx0 << 8) + fx1;
        unsigned short u0 = (fu0 << 8) + fu1;
        unsigned short y1 = (sx0 << 8) + sx1;
        unsigned short v1 = (sv0 << 8) + sv1;

        float factor = (pow(2, 16) - 1) / (pow(2, 8) - 1);
        p_value.a = 0xff;
        if (p_pos.x % 2)
        {
            p_value.x = y0 / factor;
            p_value.y = u0 / factor;
            p_value.z = v1 / factor;
        }
        else
        {
            p_value.x = y1 / factor;
            p_value.y = u0 / factor;
            p_value.z = v1 / factor;
        }
    }
    else if (yuv_format == IMAGE_FORMAT_422H)
    {
        int index = p_pos.x / 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + p_pos.y * width + index);
        p_value.y = *(src + width * height + width * height / 2 + p_pos.y * width + index);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_P010)
    {

        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned short y = *((unsigned short *)src + p_pos.y * width + p_pos.x);
        unsigned short u = *((unsigned short *)src + nv_step + nv_index);
        unsigned short v = *((unsigned short *)src + nv_step + nv_index + 1);
        p_value.a = 0xff;
        p_value.x = (y & 0xff00) >> 8;
        p_value.y = (u & 0xff00) >> 8;
        p_value.z = (v & 0xff00) >> 8;
    }
    else if (yuv_format == IMAGE_FORMAT_P016)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        unsigned short y = *((unsigned short *)src + p_pos.y * width + p_pos.x);
        unsigned short u = *((unsigned short *)src + nv_step + nv_index);
        unsigned short v = *((unsigned short *)src + nv_step + nv_index + 1);
        p_value.a = 0xff;
        p_value.x = (y & 0xff00) >> 8;
        p_value.y = (u & 0xff00) >> 8;
        p_value.z = (v & 0xff00) >> 8;
    }
    else if (yuv_format == IMAGE_FORMAT_NV12)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + nv_step + nv_index);
        p_value.z = *(src + nv_step + nv_index + 1);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_NV21)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x / 2) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + nv_step + nv_index);
        p_value.z = *(src + nv_step + nv_index + 1);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_YV12)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + nv_index);
        p_value.y = *(src + width * height + width * height / 4 + nv_index);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_I420)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + width * height + nv_index);
        p_value.z = *(src + width * height + width * height / 4 + nv_index);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_I010)
    {
        int nv_index = (p_pos.y / 2) * width / 2 + (p_pos.x / 2) * 2;
        unsigned char tfy0 = *(src + p_pos.y * width + p_pos.x);
        unsigned char tfy1 = *(src + p_pos.y * width + p_pos.x + 1);

        unsigned char tfu0 = *(src + width * height + nv_index);
        unsigned char tfu1 = *(src + width * height + nv_index + 1);

        unsigned char tfv0 = *(src + width * height + width * height / 4 + nv_index);
        unsigned char tfv1 = *(src + width * height + width * height / 4 + nv_index + 1);
        unsigned short fy0 = tfy0, fy1 = tfy1, fu0 = tfu0, fu1 = tfu1, fv0 = tfv0, fv1 = tfv1;
        unsigned short y0 = (fy0 << 8) + fy1;
        unsigned short u0 = (fu0 << 8) + fu1;
        unsigned short v0 = (fv0 << 8) + fv1;
        float factor = (pow(2, 10) - 1) / (pow(2, 8) - 1);
        p_value.x = y0 / factor;
        p_value.y = u0 / factor;
        p_value.z = v0 / factor;
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_422V)
    {
        int index = p_pos.x / 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.z = *(src + width * height + index * width + p_pos.x);
        p_value.y = *(src + width * height + width * height / 2 + index * width + p_pos.x);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_NV11)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width / 2 + (p_pos.x / 4) * 2;
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + nv_step + nv_index);
        p_value.z = *(src + nv_step + nv_index + 1);
        p_value.a = 0xff;
    }
    else if (yuv_format == IMAGE_FORMAT_411P)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width / 4 + (p_pos.x / 4);
        p_value.x = *(src + p_pos.y * width + p_pos.x);
        p_value.y = *(src + nv_step + nv_index);
        p_value.z = *(src + nv_step + nv_step / 4 + nv_index);
        p_value.a = 0xff;
    }
    else
    {
        LOGE("not supported yuv format %d,%s", yuv_format, mapFormatToString(yuv_format).c_str());
        return -1;
    }
    return 0;
}