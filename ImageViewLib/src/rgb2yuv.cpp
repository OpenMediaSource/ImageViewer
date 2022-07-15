#include "rgb2yuv.h"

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

static  long long rgb_yr[256], rgb_yg[256], rgb_yb[256];
static  long long rgb_ur[256], rgb_ug[256], rgb_ub[256];
static  long long rgb_vr[256], rgb_vg[256], rgb_vb[256];


static int init_rgb_to_yuv_table_flag=0;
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

        rgb_yr[i] = (263*i+16384)>>10;
        rgb_ur[i] = (131072-152*i)>>10;
        rgb_vr[i] = (131072+450*i)>>10;
        rgb_yg[i] = (516*i)>>10;
        rgb_ug[i] =  (298*i)>>10;
        rgb_vg[i] =  (377*i)>>10;
        rgb_yb[i] = (100*i)>>10;
        rgb_ub[i] = (450*i)>>10;
        rgb_vb[i] = (73*i)>>10;
    }
}
int rgb_to_yuv(unsigned char* rgb,int rgb_format,unsigned char* yuv,int yuv_format,unsigned int width,unsigned int height)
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
        PixPos p_pos={i,j};
        PixValue p_get_value;
        if(getPixValueByFormat(rgb,width,height,p_get_value,p_pos,rgb_format))
        {
           printf("get rgb value by format failed \n");
           return -1;
        }
        y = MAX (0, MIN (255, (rgb_yr[p_get_value.x]+rgb_yg[p_get_value.y]+rgb_yb[p_get_value.z])));   //R value
        u = MAX (0, MIN (255, (rgb_ur[p_get_value.x]-rgb_ug[p_get_value.y]+rgb_ub[p_get_value.z])));   //B value
        v = MAX (0, MIN (255, (rgb_vr[p_get_value.x]-rgb_vg[p_get_value.y]-rgb_vb[p_get_value.z]))); //G value
        a = p_get_value.a;
        PixValue p_set_value={y,u,v,a};
        if(setPixValueByFormat(yuv,width,height,p_set_value,p_pos,yuv_format))
        {
           printf("set yuv value by format failed \n");
           return -1;
        }
    }
    return 0;
}

int rgb_to_rgb(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height)
{
    unsigned char r, g, b, a;
    for (unsigned int i = 0; i < width; i++)
        for (unsigned int j = 0; j < height; j++)
        {
            PixPos p_pos={i,j};
            PixValue p_get_value;
            if(getPixValueByFormat(src,width,height,p_get_value,p_pos,src_format))
            {
               printf("get rgb value by format failed \n");
               return -1;
            }
            r=p_get_value.x;
            g=p_get_value.y;
            b=p_get_value.z;
            a=p_get_value.a;
            PixValue p_set_value={r,g,b,a};
            if(setPixValueByFormat(dst,width,height,p_set_value,p_pos,dst_format))
            {
               printf("set rgb value by format failed \n");
               return -1;
            }
        }
    return 0;
}
