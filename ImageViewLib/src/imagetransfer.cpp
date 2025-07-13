#include "imagetransfer.h"
#include "log.h"

#define DECLARE_TRANSTR_ALGORITHM_RUNC(a, b)       \
    static int algoritm_##a##_to_##b = 0;          \
    int set_##a##_to_##b##_algoritm(int algorithm) \
    {                                              \
        algoritm_##a##_to_##b = algorithm;         \
        return 0;                                  \
    }

#define TRANSFER_ALGORITHM_VALUE(a, b) algoritm_##a##_to_##b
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
void init_rgb_to_yuv_table()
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
DECLARE_TRANSTR_ALGORITHM_RUNC(rgb, yuv)
int rgb_to_yuv(unsigned char *rgb, int rgb_format, unsigned char *yuv, int yuv_format, unsigned int width, unsigned int height)
{
    unsigned char y, u, v, a;
    if (init_rgb_to_yuv_table_flag == 0)
    {
        init_rgb_to_yuv_table();
        init_rgb_to_yuv_table_flag = 1;
    }
    for (unsigned int i = 0; i < width; i++)
        for (unsigned int j = 0; j < height; j++)
        {
            PixPos p_pos = {i, j};
            PixValue p_get_value;
            if (getPixValueByFormat(rgb, width, height, p_get_value, p_pos, rgb_format))
            {
                LOGE("get value by format %s failed ", mapFormatToString(rgb_format).c_str());
                return -1;
            }
            y = MAX(0, MIN(255, (rgb_yr[p_get_value.x] + rgb_yg[p_get_value.y] + rgb_yb[p_get_value.z]))); // R value
            u = MAX(0, MIN(255, (rgb_ur[p_get_value.x] - rgb_ug[p_get_value.y] + rgb_ub[p_get_value.z]))); // B value
            v = MAX(0, MIN(255, (rgb_vr[p_get_value.x] - rgb_vg[p_get_value.y] - rgb_vb[p_get_value.z]))); // G value
            a = p_get_value.a;
            PixValue p_set_value = {y, u, v, a};
            if (setPixValueByFormat(yuv, width, height, p_set_value, p_pos, yuv_format))
            {
                LOGE("set value by format %s failed ", mapFormatToString(rgb_format).c_str());
                return -1;
            }
        }
    return 0;
}

DECLARE_TRANSTR_ALGORITHM_RUNC(rgb, rgb)
int rgb_to_rgb(unsigned char *src, int src_format, unsigned char *dst, int dst_format, unsigned int width, unsigned int height)
{
    unsigned char r, g, b, a;
    for (unsigned int i = 0; i < width; i++)
        for (unsigned int j = 0; j < height; j++)
        {
            PixPos p_pos = {i, j};
            PixValue p_get_value;
            if (getPixValueByFormat(src, width, height, p_get_value, p_pos, src_format))
            {
                LOGE("get value by format %s failed ", mapFormatToString(src_format).c_str());
                return -1;
            }
            r = p_get_value.x;
            g = p_get_value.y;
            b = p_get_value.z;
            a = p_get_value.a;
            PixValue p_set_value = {r, g, b, a};
            if (setPixValueByFormat(dst, width, height, p_set_value, p_pos, dst_format))
            {
                LOGE("set value by format %s failed ", mapFormatToString(dst_format).c_str());
                return -1;
            }
        }
    return 0;
}

DECLARE_TRANSTR_ALGORITHM_RUNC(rgb, raw)
int rgb_to_raw(unsigned char *src, int src_format, unsigned char *dst, int dst_format, unsigned int width, unsigned int height)
{
    return rgb_to_rgb(src, src_format, dst, dst_format, width, height);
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
void init_yuv_to_rgb_table()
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

DECLARE_TRANSTR_ALGORITHM_RUNC(yuv, rgb)
int yuv_to_rgb(unsigned char *yuv, int yuv_format, unsigned char *rgb, int rgb_format, unsigned int width, unsigned int height)
{
    unsigned char r, g, b, a;
    unsigned long start_time, stop_time;
    if (init_yuv_to_rgb_table_flag == 0)
    {
        init_yuv_to_rgb_table();
        init_yuv_to_rgb_table_flag = 1;
    }
    start_time = getCurrentTime();
    LOGD("start yuv to rgb process at %lu", start_time);
    for (unsigned int i = 0; i < width; i++)
        for (unsigned int j = 0; j < height; j++)
        {
            PixPos p_pos = {i, j};
            PixValue p_get_value;
            if (getPixValueByFormat(yuv, width, height, p_get_value, p_pos, yuv_format))
            {
                LOGE("get value by format %s failed", mapFormatToString(yuv_format).c_str());
                return -1;
            }
            r = MAX(0, MIN(255, (yuv_y[p_get_value.x] + yuv_v1[p_get_value.z]) >> BITS_TRANSFER));                         // R value
            g = MAX(0, MIN(255, (yuv_y[p_get_value.x] - yuv_u1[p_get_value.y] - yuv_v2[p_get_value.z]) >> BITS_TRANSFER)); // B value
            b = MAX(0, MIN(255, (yuv_y[p_get_value.x] + yuv_u2[p_get_value.y]) >> BITS_TRANSFER));                         // G value
            a = p_get_value.a;
            PixValue p_set_value = {r, g, b, a};
            if (setPixValueByFormat(rgb, width, height, p_set_value, p_pos, rgb_format))
            {
                LOGE("set value by format %s failed", mapFormatToString(rgb_format).c_str());
                return -1;
            }
        }
    stop_time = getCurrentTime();
    LOGD("finish yuv to rgb process at %lu", stop_time);
    LOGD("yuv to rgb process cost %lu us", stop_time - start_time);
    return 0;
}

DECLARE_TRANSTR_ALGORITHM_RUNC(yuv, yuv)
int yuv_to_yuv(unsigned char *src, int src_format, unsigned char *dst, int dst_format, unsigned int width, unsigned int height)
{
    unsigned char y, u, v, a;
    for (unsigned int i = 0; i < width; i++)
        for (unsigned int j = 0; j < height; j++)
        {
            PixPos p_pos = {i, j};
            PixValue p_get_value;
            if (getPixValueByFormat(src, width, height, p_get_value, p_pos, src_format))
            {
                LOGE("get value by format %s failed", mapFormatToString(src_format).c_str());
                return -1;
            }
            y = p_get_value.x;
            u = p_get_value.y;
            v = p_get_value.z;
            a = p_get_value.a;
            PixValue p_set_value = {y, u, v, a};
            if (setPixValueByFormat(dst, width, height, p_set_value, p_pos, dst_format))
            {
                LOGE("set value by format %s failed", mapFormatToString(dst_format).c_str());
                return -1;
            }
        }
    return 0;
}
extern int bayerHQLinear(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile);
extern int bayerBilinear(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile);
extern int bayerNearest(const uint8_t *bayer, uint8_t *rgb888, int width, int height, int tile);
extern int bayerEdgeSense(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile);

DECLARE_TRANSTR_ALGORITHM_RUNC(raw, rgb)
int raw_to_rgb(unsigned char *src, int src_format, unsigned char *dst, int dst_format, unsigned int width, unsigned int height)
{
    if (isRAWFormat(src_format) && isRGBFormat(dst_format))
    {
        uint8_t *rgb24 = NULL;
        if (dst_format == IMAGE_FORMAT_RGB24)
        {
            rgb24 = src;
        }
        else
        {
            rgb24 = calloc(1, width * height * 3);
        }
        switch (TRANSFER_ALGORITHM_VALUE(raw, rgb))
        {
        case TRANSFER_ALGRITHM_DEFAULT:
        case TRANSFER_ALGRITHM_RAW2RGB_BILIEANER:
            bayerBilinear(src, rgb24, width, height, src_format);
            break;
        case TRANSFER_ALGRITHM_RAW2RGB_NEAREST:
            bayerNearest(src, rgb24, width, height, src_format);
            break;
        case TRANSFER_ALGRITHM_RAW2RGB_HQLIEANER:
            bayerHQLinear(src, rgb24, width, height, src_format);
            break;
        case TRANSFER_ALGRITHM_RAW2RGB_EDGE_SENSE:
            bayerEdgeSense(src, rgb24, width, height, src_format);
            break;
        default:
            LOGE("not supporter algorithm value %d in raw to rgb", TRANSFER_ALGORITHM_VALUE(raw, rgb));
            break;
        }
        if (dst_format != IMAGE_FORMAT_RGB24)
        {
            rgb_to_rgb(rgb24, src_format, dst, dst_format, width, height);
            free(rgb24);
        }
    }
    else
    {
        LOGE("not supporter src format %s to rgb", mapFormatToString(src_format).c_str());
    }
}

DECLARE_TRANSTR_ALGORITHM_RUNC(raw, raw)
int raw_to_raw(unsigned char *src, int src_format, unsigned char *dst, int dst_format, unsigned int width, unsigned int height)
{
    return 0;
}