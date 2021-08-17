#include "yuv2rgb.h"

static long YUV444_Y[256], YUV444_U1[256], YUV444_U2[256], YUV444_V1[256], YUV444_V2[256];
/*
 * original formula :
 * R = 1.164*Y + 1.596 * V - 222.9
 * G = 1.164*Y - 0.392 * U - 0.823 * V+ 135.6
 * B = 1.164*Y + 2.017 * U- 276.8
 * used formula :
 * R = 1.164*Y + 1.596 * V - 222.9
 * B = 1.164*Y + 2.017 * U - 276.8
 * G = (R+B)/2 - 1.621 * V - 1.4005 * U + 385.45
*/
void init_yuv444p_table()
{
    //     R = 1.164*Y + 1.596 * V - 222.9
    //     G = 1.164*Y - 0.392 * U - 0.823 * V+ 135.6
    //     B = 1.164*Y + 2.017 * U- 276.8
    // it can almostly equal to:
    //     R = (9535*Y + 13074 * V - 1825997)/8192
    //     G = (9535*Y - 3211 * U - 6742 * V+ 1110835)/8192
    //     B = (9535*Y + 16523 * U- 2267545)/8192
    // Initialize table
    for (int i = 0; i < 256; i++)
    {
        YUV444_Y[i]  = 9535 * i;
        YUV444_U1[i]  = 3211 * i;
        YUV444_U2[i]  = 20238 * i-2267545;
        YUV444_V1[i] = 16523 * i- 1825997;
        YUV444_V2[i] = 6742 * i - 1110835;
    }
}
int yuv_to_rgb24(unsigned char* yuv,unsigned char* rgb, int width, int height)
{
    int y, cb, cr;
    int r, g, b;
    int i = 0;
    unsigned char* p_y;
    unsigned char* p_u;
    unsigned char* p_v;
    unsigned char* p_rgb;
    static int init_yuv444p = 0;    // just do it once

    p_y = yuv;
    p_u = p_y + 1;
    p_v = p_u + 2;
    p_rgb = rgb;

    if (init_yuv444p == 0)
    {
        init_yuv444p_table();
        init_yuv444p = 1;
    }

    for (i = 0; i < width * height; i++)
    {
        y  = p_y[0];
        cb = p_u[0];
        cr = p_v[0];

        r = MAX (0, MIN (255, (YUV444_Y[y]+YUV444_V1[cr])>>13));   //R value
        b = MAX (0, MIN (255, (YUV444_Y[y]-YUV444_U1[cr]-YUV444_V2[cb])>>13));   //B value
        g = MAX (0, MIN (255, (YUV444_Y[y]+YUV444_U2[cr])>>13)); //G value

        // 此处可调整RGB排序，BMP图片排序为BGR
        // 默认排序为：RGB
        p_rgb[0] = r;
        p_rgb[1] = g;
        p_rgb[2] = b;

        p_y += 1;
        p_u += 1;
        p_v += 1;
        p_rgb += 3;
    }
    return 0;
}

static long Y1[256], Y2[256], U[256], V[256];

void init_yuv422p_table()
{
    int i;
    // Initialize table
    for (i = 0; i < 256; i++)
    {
        V[i]  = 15938 * i - 2221300;
        U[i]  = 20238 * i - 2771300;
        Y1[i] = 11644 * i;
        Y2[i] = 19837 * i - 311710;
    }
}

int yv16_to_rgb24(unsigned char* yv16, unsigned char* rgb, int width, int height)
{
    int y, cb, cr;
    int r, g, b;
    int i = 0;
    unsigned char* p_y;
    unsigned char* p_u;
    unsigned char* p_v;
    unsigned char* p_rgb;
    static int init_yuv422p = 0;    // just do it once

    p_y = yv16;
    p_u = p_y + width * height;
    p_v = p_u + width * height / 2;
    p_rgb = rgb;

    if (init_yuv422p == 0)
    {
        init_yuv422p_table();
        init_yuv422p = 1;
    }

    for (i = 0; i < width * height / 2; i++)
    {
        y  = p_y[0];
        cb = p_u[0];
        cr = p_v[0];

        r = MAX (0, MIN (255, (V[cr] + Y1[y])/10000));   //R value
        b = MAX (0, MIN (255, (U[cb] + Y1[y])/10000));   //B value
        g = MAX (0, MIN (255, (Y2[y] - 5094*(r) - 1942*(b))/10000)); //G value

        // 此处可调整RGB排序，BMP图片排序为BGR
        // 默认排序为：RGB
        p_rgb[0] = r;
        p_rgb[1] = g;
        p_rgb[2] = b;

        y  = p_y[1];
        cb = p_u[0];
        cr = p_v[0];
        r = MAX (0, MIN (255, (V[cr] + Y1[y])/10000));   //R value
        b = MAX (0, MIN (255, (U[cb] + Y1[y])/10000));   //B value
        g = MAX (0, MIN (255, (Y2[y] - 5094*(r) - 1942*(b))/10000)); //G value

        p_rgb[3] = r;
        p_rgb[4] = g;
        p_rgb[5] = b;

        p_y += 2;
        p_u += 1;
        p_v += 1;
        p_rgb += 6;
    }
    return 0;
}

/**
内存分布
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |...                 |   h
            |...                 |
            |                    |
            +--------------------+
            |U0V0U1V1            |
            |...                 |   h
            |...                 |
            |                    |
            +--------------------+
                w/2
*/
int p208_to_rgb24(unsigned char* p208, unsigned char* rgb, int width, int height)
{
    int y, cb, cr;
    int r, g, b;
    int i = 0;
    unsigned char* p_y;
    unsigned char* p_uv;
    unsigned char* p_rgb;
    static int init_yuv422sp = 0;    // just do it once

    p_y = p208;
    p_uv = p_y + width * height;    // uv分量在Y后面
    p_rgb = rgb;

    if (init_yuv422sp == 0)
    {
        init_yuv422p_table();
        init_yuv422sp = 1;
    }

    for (i = 0; i < width * height / 2; i++)
    {
        y  = p_y[0];
        cb = p_uv[0];
        cr = p_uv[1];    // v紧跟u，在u的下一个位置

        r = MAX (0, MIN (255, (V[cr] + Y1[y])/10000));   //R value
        b = MAX (0, MIN (255, (U[cb] + Y1[y])/10000));   //B value
        g = MAX (0, MIN (255, (Y2[y] - 5094*(r) - 1942*(b))/10000)); //G value

        // 此处可调整RGB排序，BMP图片排序为BGR
        // 默认排序为：RGB
        p_rgb[0] = r;
        p_rgb[1] = g;
        p_rgb[2] = b;

        y  = p_y[1];
        cb = p_uv[0];
        cr = p_uv[1];
        r = MAX (0, MIN (255, (V[cr] + Y1[y])/10000));   //R value
        b = MAX (0, MIN (255, (U[cb] + Y1[y])/10000));   //B value
        g = MAX (0, MIN (255, (Y2[y] - 5094*(r) - 1942*(b))/10000)); //G value

        p_rgb[3] = r;
        p_rgb[4] = g;
        p_rgb[5] = b;

        p_y += 2;
        p_uv += 2;
        p_rgb += 6;
    }
    return 0;
}
int yuyv_to_rgb(unsigned char *yuyv,unsigned char *rgb,int iWidth,int iHeight)
{

    return 0;
}

static long int crv_tab[256];
static long int cbu_tab[256];
static long int cgu_tab[256];
static long int cgv_tab[256];
static long int tab_76309[256];
static unsigned char clp[1024];   //for clip in CCIR601

void init_yuv420p_table()
{
    long int crv,cbu,cgu,cgv;
    int i,ind;

    crv = 104597; cbu = 132201;  /* fra matrise i global.h */
    cgu = 25675;  cgv = 53279;

    for (i = 0; i < 256; i++)
    {
        crv_tab[i] = (i-128) * crv;
        cbu_tab[i] = (i-128) * cbu;
        cgu_tab[i] = (i-128) * cgu;
        cgv_tab[i] = (i-128) * cgv;
        tab_76309[i] = 76309*(i-16);
    }

    for (i = 0; i < 384; i++)
        clp[i] = 0;
    ind = 384;
    for (i = 0;i < 256; i++)
        clp[ind++] = i;
    ind = 640;
    for (i = 0;i < 384; i++)
        clp[ind++] = 255;
}

int i420_to_rgb24(unsigned char* i420,unsigned char* rgb, int width,int height)
{
    int y1, y2, u, v;
    unsigned char *py1, *py2;
    int i, j, c1, c2, c3, c4;
    unsigned char *d1, *d2;
    unsigned char *src_u, *src_v;
    static int init_yuv420p = 0;

    src_u = i420 + width * height;   // u
    src_v = src_u + width * height / 4;  // v

    py1 = i420;// y
    py2 = py1 + width;
    d1 = rgb;
    d2 = d1 + 3 * width;

    if (init_yuv420p == 0)
    {
        init_yuv420p_table();
        init_yuv420p = 1;
    }

    for (j = 0; j < height; j += 2)
    {
        for (i = 0; i < width; i += 2)
        {
            u = *src_u++;
            v = *src_v++;

            c1 = crv_tab[v];
            c2 = cgu_tab[u];
            c3 = cgv_tab[v];
            c4 = cbu_tab[u];

            //up-left
            y1 = tab_76309[*py1++];
            *d1++ = clp[384+((y1 + c1)>>16)];
            *d1++ = clp[384+((y1 - c2 - c3)>>16)];
            *d1++ = clp[384+((y1 + c4)>>16)];

            //down-left
            y2 = tab_76309[*py2++];
            *d2++ = clp[384+((y2 + c1)>>16)];
            *d2++ = clp[384+((y2 - c2 - c3)>>16)];
            *d2++ = clp[384+((y2 + c4)>>16)];

            //up-right
            y1 = tab_76309[*py1++];
            *d1++ = clp[384+((y1 + c1)>>16)];
            *d1++ = clp[384+((y1 - c2 - c3)>>16)];
            *d1++ = clp[384+((y1 + c4)>>16)];

            //down-right
            y2 = tab_76309[*py2++];
            *d2++ = clp[384+((y2 + c1)>>16)];
            *d2++ = clp[384+((y2 - c2 - c3)>>16)];
            *d2++ = clp[384+((y2 + c4)>>16)];
        }
        d1  += 3*width;
        d2  += 3*width;
        py1 += width;
        py2 += width;
    }
    return 0;
}
int nv12_to_rgb24(unsigned char *nv12, unsigned char *rgb, int width, int height)
{
    return 0;
}
int nv21_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height)
{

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

