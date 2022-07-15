#include "yuv2rgb.h"
#include "log.h"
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
static int init_yuv_to_rgb_table_flag = 0;    // just do it once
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
        yuv_y[i]  = (9535 * i);
        yuv_u1[i]  = (3203 * i);
        yuv_u2[i]  = (16531 * i-2268364);
        yuv_v1[i] = (13074 * i- 1825997);
        yuv_v2[i] = (6660 * i - 1110016);
    }
}

int yuv_to_rgb(unsigned char* yuv,int yuv_format,unsigned char* rgb,int rgb_format, unsigned int width,unsigned int height)
{
    unsigned char r, g, b, a;
    unsigned long start_time,stop_time;
    if (init_yuv_to_rgb_table_flag == 0)
    {
        init_yuv_to_rgb_table();
        init_yuv_to_rgb_table_flag = 1;
    }
    start_time=getCurrentTime();
    LOGD("start yuv to rgb process at %lu",start_time);
    for (unsigned int i = 0; i <width ; i++)
        for (unsigned int j = 0; j < height; j++)
        {
            PixPos p_pos={i,j};
            PixValue p_get_value;
            if(getPixValueByFormat(yuv,width,height,p_get_value,p_pos,yuv_format))
            {
                LOGE("get yuv value by format failed");
                return -1;
            }
            r = MAX (0, MIN (255, (yuv_y[p_get_value.x]+yuv_v1[p_get_value.z])>>BITS_TRANSFER));   //R value
            g = MAX (0, MIN (255, (yuv_y[p_get_value.x]-yuv_u1[p_get_value.y]-yuv_v2[p_get_value.z])>>BITS_TRANSFER));   //B value
            b = MAX (0, MIN (255, (yuv_y[p_get_value.x]+yuv_u2[p_get_value.y])>>BITS_TRANSFER)); //G value
            a = p_get_value.a;
            PixValue p_set_value={r,g,b,a};
            if(setPixValueByFormat(rgb,width,height,p_set_value,p_pos,rgb_format))
            {
                LOGE("set rgb value by format failed");
                return -1;
            }
        }
    stop_time=getCurrentTime();
    LOGD("finish yuv to rgb process at %lu",stop_time);
    LOGD("yuv to rgb process cost %lu us",stop_time-start_time);
    return 0;
}
int yuv_to_yuv(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width, unsigned int height)
{
    unsigned char y, u, v, a;
    for (unsigned int i = 0; i <width  ; i++)
        for (unsigned int j = 0; j <height ; j++)
        {
            PixPos p_pos={i,j};
            PixValue p_get_value;
            if(getPixValueByFormat(src,width,height,p_get_value,p_pos,src_format))
            {
                printf("get yuv value by format failed \n");
                return -1;
            }
            y=p_get_value.x;
            u=p_get_value.y;
            v=p_get_value.z;
            a=p_get_value.a;
            PixValue p_set_value={y,u,v,a};
            if(setPixValueByFormat(dst,width,height,p_set_value,p_pos,dst_format))
            {
                printf("set rgb value by format failed \n");
                return -1;
            }
        }
    return 0;
}
