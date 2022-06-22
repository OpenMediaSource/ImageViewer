#include "yuv2rgb.h"
#include "log.h"

static long yuv_y[256], yuv_u1[256], yuv_u2[256], yuv_v1[256], yuv_v2[256];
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
            b = MAX (0, MIN (255, (yuv_y[p_get_value.x]-yuv_u1[p_get_value.y]-yuv_v2[p_get_value.z])>>BITS_TRANSFER));   //B value
            g = MAX (0, MIN (255, (yuv_y[p_get_value.x]+yuv_u2[p_get_value.y])>>BITS_TRANSFER)); //G value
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
///
///
/// \brief YUV internal transfer func
///
///
int p208_to_yv16(unsigned char* p208, unsigned char* yv16, int width, int height)
{
    int i, j;
    int y_size;
    int uv_size;
    unsigned char* p_y1;
    unsigned char* p_uv;

    unsigned char* p_y2;
    unsigned char* p_u;
    unsigned char* p_v;

    y_size = uv_size = width * height;

    p_y1 = p208;
    p_uv = p208 + y_size;

    p_y2 = yv16;
    p_u  = yv16 + y_size;
    p_v  = p_u + width * height / 2;

    memcpy(p_y2, p_y1, y_size);

    for (j = 0, i = 0; j < uv_size; j+=2, i++)
    {
        p_u[i] = p_uv[j];
        p_v[i] = p_uv[j+1];
    }
    return 0;
}

int nv12_to_i420(unsigned char* nv12, unsigned char* i420, int width, int height)
{
    int i, j;
    int y_size = width * height;

    unsigned char* y = nv12;
    unsigned char* uv = nv12 + y_size;

    unsigned char* y_tmp = i420;
    unsigned char* u_tmp = i420 + y_size;
    unsigned char* v_tmp = i420 + y_size * 5 / 4;
    // y
    memcpy(y_tmp, y, y_size);
    // u
    for (j = 0, i = 0; j < y_size/2; j+=2, i++)
    {
        u_tmp[i] = uv[j];
        v_tmp[i] = uv[j+1];
    }
    return 0;
}

int nv21_to_i420(const unsigned char* nv12, unsigned char* i420,int image_width, int image_height)
{
    unsigned char* p = i420;
    memcpy(p, nv12, image_width * image_height * 3 / 2);
    const unsigned char *pNV = nv12 + image_width * image_height;
    unsigned char *pU = p + image_width * image_height;
    unsigned char *pV = p + image_width * image_height + ((image_width * image_height)>>2);
    for (int i=0; i<(image_width * image_height)/2; i++)
    {
        if((i%2)==0)
            *pV++=*(pNV+i);
        else
            *pU++=*(pNV+i);
    }
    return 0;
}

int yuyv_to_i420(const unsigned char *yuyv, unsigned char *i420, unsigned int width, unsigned int height)
{
    unsigned char *y = i420;
    unsigned char *u = i420 + width*height;
    unsigned char *v = i420 + width*height + width*height/4;

    unsigned int i,j;
    unsigned int base_h;
    unsigned int  is_u = 1;
    unsigned int y_index = 0, u_index = 0, v_index = 0;
    unsigned long yuv422_length = 2 * width * height;
    //序列为YU YV YU YV，一个yuv422帧的长度 width * height * 2 个字节
    //丢弃偶数行 u v
    for(i=0; i<yuv422_length; i+=2)
    {
        *(y+y_index) = *(yuyv+i);
        y_index++;
    }
    for(i=0; i<height; i+=2)
    {
        base_h = i*width*2;
        for(j=base_h+1; j<base_h+width*2; j+=2)
        {
            if(is_u)
            {
                *(u+u_index) = *(yuyv+j);
                u_index++;
                is_u = 0;
            }
            else
            {
                *(v+v_index) = *(yuyv+j);
                v_index++;
                is_u = 1;
            }
        }
    }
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
