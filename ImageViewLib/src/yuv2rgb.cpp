#include "yuv2rgb.h"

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

int get_yuv_value_by_format(unsigned char* src,int width,int height,pix_value& p_value,pix_pos& p_pos,int yuv_format)
{
    LOG_CHECK_COND_RETURN(src==nullptr,-1,"src is nullptr");
    if(yuv_format==IMAGE_FORMAT_YUV)
    {
        int pix_stride=3;
        p_value.x=*(src+(p_pos.x*width+p_pos.y)*pix_stride);
        p_value.y=*(src+(p_pos.x*width+p_pos.y)*pix_stride+1);
        p_value.z=*(src+(p_pos.x*width+p_pos.y)*pix_stride+2);
        p_value.a=0xff;
    }
    else if(yuv_format==IMAGE_FORMAT_AYUV)
    {
        int pix_stride=4;
        p_value.x=*(src+(p_pos.x*width+p_pos.y)*pix_stride);
        p_value.y=*(src+(p_pos.x*width+p_pos.y)*pix_stride+1);
        p_value.z=*(src+(p_pos.x*width+p_pos.y)*pix_stride+2);
        p_value.a=*(src+(p_pos.x*width+p_pos.y)*pix_stride+3);
    }
    else if(yuv_format==IMAGE_FORMAT_444P)
    {
        p_value.x=*(src+p_pos.x*width+p_pos.y);
        p_value.y=*(src+width*height+p_pos.x*width+p_pos.y);
        p_value.z=*(src+width*height*2+p_pos.x*width+p_pos.y);
        p_value.a=0xff;
//        p_value.x=0xff;
//        p_value.y=0xff;
//        p_value.z=0xff;
//        p_value.a=0xff;
    }
    else if(yuv_format==IMAGE_FORMAT_YV24)
    {
        p_value.x=*(src+p_pos.x*width+p_pos.y);
        p_value.z=*(src+width*height+p_pos.x*width+p_pos.y);
        p_value.y=*(src+width*height*2+p_pos.x*width+p_pos.y);
        p_value.a=0xff;
    }
    else if(yuv_format==IMAGE_FORMAT_YV32)
    {
        p_value.x=*(src+p_pos.x*width+p_pos.y);
        p_value.z=*(src+width*height+p_pos.x*width+p_pos.y);
        p_value.y=*(src+width*height*2+p_pos.x*width+p_pos.y);
        p_value.a=*(src+width*height*3+p_pos.x*width+p_pos.y);
    }
    else if(yuv_format==IMAGE_FORMAT_Y410)
    {
        int pix_stride=4;
        unsigned char sa=*(src+(p_pos.x*width+p_pos.y)*pix_stride);
        unsigned char sz=*(src+(p_pos.x*width+p_pos.y)*pix_stride+1);
        unsigned char sx=*(src+(p_pos.x*width+p_pos.y)*pix_stride+2);
        unsigned char sy=*(src+(p_pos.x*width+p_pos.y)*pix_stride+3);
        unsigned short a=sa,x=sx,y=sy,z=sz;
        float factor=(pow(2,10)-1)/(pow(2,8)-1);
        float factor_a=(pow(2,2)-1)/(pow(2,8)-1);
        unsigned short ta=((a&0xc0)>>6);
        unsigned short tv=((a&0x3f)<<4)+((z&0xf0)>>4);
        unsigned short ty=((z&0x0f)<<6)+((x&0xfc)>>2);
        unsigned short tu=((x&0x03)<<8)+y;
        p_value.a=ta/factor_a;
        p_value.x=ty/factor;
        p_value.y=tu/factor;
        p_value.z=tv/factor;
    }
    else if(yuv_format==IMAGE_FORMAT_Y416)
    {
        int pix_stride=8;
        unsigned char x0=*(src+(p_pos.x*width+p_pos.y)*pix_stride);
        unsigned char x1=*(src+(p_pos.x*width+p_pos.y)*pix_stride+1);
        unsigned char y0=*(src+(p_pos.x*width+p_pos.y)*pix_stride+2);
        unsigned char y1=*(src+(p_pos.x*width+p_pos.y)*pix_stride+3);
        unsigned char z0=*(src+(p_pos.x*width+p_pos.y)*pix_stride+4);
        unsigned char z1=*(src+(p_pos.x*width+p_pos.y)*pix_stride+5);
        unsigned char a0=*(src+(p_pos.x*width+p_pos.y)*pix_stride+6);
        unsigned char a1=*(src+(p_pos.x*width+p_pos.y)*pix_stride+7);
        float factor=(pow(2,16)-1)/(pow(2,8)-1);
        p_value.a=((x0<<8)+x1)/factor;
        p_value.z=((y0<<8)+y1)/factor;
        p_value.x=((z0<<8)+z1)/factor;
        p_value.y=((a0<<8)+a1)/factor;
    }
    else if(yuv_format==IMAGE_FORMAT_YUY2)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char y0=*(src+(p_pos.x*width+index)*pix_stride);
        unsigned char u0=*(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char y1=*(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char v1=*(src+(p_pos.x*width+index)*pix_stride+3);
        if(p_pos.y%2==0)
        {
            p_value.x=y0;
            p_value.y=u0;
            p_value.z=v1;
            p_value.a=0xff;
        }
        else
        {
           p_value.x=y1;
           p_value.y=u0;
           p_value.z=v1;
           p_value.a=0xff;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_VYUY)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char v0=*(src+(p_pos.x*width+index)*pix_stride);
        unsigned char y0=*(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char u1=*(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char y1=*(src+(p_pos.x*width+index)*pix_stride+3);
        if(p_pos.y%2==0)
        {
            p_value.x=y0;
            p_value.y=u1;
            p_value.z=v0;
            p_value.a=0xff;
        }
        else
        {
           p_value.x=y1;
           p_value.y=u1;
           p_value.z=v0;
           p_value.a=0xff;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_YVYU)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char y0=*(src+(p_pos.x*width+index)*pix_stride);
        unsigned char v0=*(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char y1=*(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char u1=*(src+(p_pos.x*width+index)*pix_stride+3);
        if(p_pos.y%2==0)
        {
            p_value.x=y0;
            p_value.y=u1;
            p_value.z=v0;
            p_value.a=0xff;
        }
        else
        {
           p_value.x=y1;
           p_value.y=u1;
           p_value.z=v0;
           p_value.a=0xff;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_P208)
    {
        int pix_stride=2;
        int index=p_pos.y/2;
        p_value.x=*(src+p_pos.x*width+p_pos.y);
        p_value.y=*(src+width*height+p_pos.x*width+index*pix_stride);
        p_value.z=*(src+width*height+p_pos.x*width+index*pix_stride+1);
        p_value.a=0xff;

    }
    else if(yuv_format==IMAGE_FORMAT_422H)
    {
        int index=p_pos.y/2;
        p_value.x=*(src+p_pos.x*width+p_pos.y);
        p_value.y=*(src+width*height+p_pos.x*width+index);
        p_value.z=*(src+width*height+p_pos.x*width+index);
        p_value.a=0xff;

    }
    else if(yuv_format==IMAGE_FORMAT_Y210)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char tfx0=*(src+(p_pos.x*width+index)*pix_stride);
        unsigned char tfx1=*(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char tfu0=*(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char tfu1=*(src+(p_pos.x*width+index)*pix_stride+3);
        unsigned char tsx0=*(src+(p_pos.x*width+index)*pix_stride+4);
        unsigned char tsx1=*(src+(p_pos.x*width+index)*pix_stride+5);
        unsigned char tsv0=*(src+(p_pos.x*width+index)*pix_stride+6);
        unsigned char tsv1=*(src+(p_pos.x*width+index)*pix_stride+7);

        unsigned short fx0=tfx0,fx1=tfx1,fu0=tfu0,fu1=tfu1,sx0=tsx0,sx1=tsx1,sv0=tsv0,sv1=tsv1;
        unsigned short y0=(fx0<<8)+(fx1&0xc0);
        unsigned short u0=(fu0<<8)+(fu1&0xc0);
        unsigned short y1=(sx0<<8)+(sx1&0xc0);
        unsigned short v1=(sv0<<8)+(sv1&0xc0);

        float factor=(pow(2,10)-1)/(pow(2,8)-1);
        p_value.a=0xff;
        if(p_pos.y%2)
        {
          p_value.x=y0/factor;
          p_value.y=u0/factor;
          p_value.z=v1/factor;
        }
        else
        {
            p_value.x=y1/factor;
            p_value.y=u0/factor;
            p_value.z=v1/factor;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_Y216)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char tfx0=*(src+(p_pos.x*width+index)*pix_stride);
        unsigned char tfx1=*(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char tfu0=*(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char tfu1=*(src+(p_pos.x*width+index)*pix_stride+3);
        unsigned char tsx0=*(src+(p_pos.x*width+index)*pix_stride+4);
        unsigned char tsx1=*(src+(p_pos.x*width+index)*pix_stride+5);
        unsigned char tsv0=*(src+(p_pos.x*width+index)*pix_stride+6);
        unsigned char tsv1=*(src+(p_pos.x*width+index)*pix_stride+7);

        unsigned short fx0=tfx0,fx1=tfx1,fu0=tfu0,fu1=tfu1,sx0=tsx0,sx1=tsx1,sv0=tsv0,sv1=tsv1;
        unsigned short y0=(fx0<<8)+fx1;
        unsigned short u0=(fu0<<8)+fu1;
        unsigned short y1=(sx0<<8)+sx1;
        unsigned short v1=(sv0<<8)+sv1;

        float factor=(pow(2,16)-1)/(pow(2,8)-1);
        p_value.a=0xff;
        if(p_pos.y%2)
        {
          p_value.x=y0/factor;
          p_value.y=u0/factor;
          p_value.z=v1/factor;
        }
        else
        {
            p_value.x=y1/factor;
            p_value.y=u0/factor;
            p_value.z=v1/factor;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_422H)
    {
        int index=p_pos.y/2;
        p_value.x=*(src+p_pos.x*width+p_pos.y);
        p_value.z=*(src+width*height+p_pos.x*width+index);
        p_value.y=*(src+width*height+width*height/2+p_pos.x*width+index);
        p_value.a=0xff;

    }
    else if(yuv_format==IMAGE_FORMAT_P010)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char tfx0=*(src+(p_pos.x*width+index)*pix_stride);
        unsigned char tfx1=*(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char tsx0=*(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char tsx1=*(src+(p_pos.x*width+index)*pix_stride+3);

        unsigned char tfu0=*(src+width*height+(p_pos.x*width+index)*pix_stride+1);
        unsigned char tfu1=*(src+width*height+(p_pos.x*width+index)*pix_stride+2);
        unsigned char tfv0=*(src+width*height+(p_pos.x*width+index)*pix_stride+3);
        unsigned char tfv1=*(src+width*height+(p_pos.x*width+index)*pix_stride+4);

        unsigned short fx0=tfx0,fx1=tfx1,fu0=tfu0,fu1=tfu1,sx0=tsx0,sx1=tsx1,fv0=tfv0,fv1=tfv1;
        unsigned short y0=(fx0<<8)+(fx1&0xc0);
        unsigned short u0=(fu0<<8)+(fu1&0xc0);
        unsigned short y1=(sx0<<8)+(sx1&0xc0);
        unsigned short v0=(fv0<<8)+(fv1&0xc0);

        float factor=(pow(2,16)-1)/(pow(2,8)-1);
        p_value.a=0xff;
        if(index%2)
        {
          p_value.x=y0/factor;
          p_value.y=u0/factor;
          p_value.z=v0/factor;
        }
        else
        {
            p_value.x=y1/factor;
            p_value.y=u0/factor;
            p_value.z=v0/factor;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_P016)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char tfx0=*(src+(p_pos.x*width+index)*pix_stride);
        unsigned char tfx1=*(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char tsx0=*(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char tsx1=*(src+(p_pos.x*width+index)*pix_stride+3);

        unsigned char tfu0=*(src+width*height+(p_pos.x*width+index)*pix_stride+1);
        unsigned char tfu1=*(src+width*height+(p_pos.x*width+index)*pix_stride+2);
        unsigned char tfv0=*(src+width*height+(p_pos.x*width+index)*pix_stride+3);
        unsigned char tfv1=*(src+width*height+(p_pos.x*width+index)*pix_stride+4);

        unsigned short fx0=tfx0,fx1=tfx1,fu0=tfu0,fu1=tfu1,sx0=tsx0,sx1=tsx1,fv0=tfv0,fv1=tfv1;
        unsigned short y0=(fx0<<8)+fx1;
        unsigned short u0=(fu0<<8)+fu1;
        unsigned short y1=(sx0<<8)+sx1;
        unsigned short v0=(fv0<<8)+fv1;

        float factor=(pow(2,16)-1)/(pow(2,8)-1);
        p_value.a=0xff;
        if(index%2)
        {
          p_value.x=y0/factor;
          p_value.y=u0/factor;
          p_value.z=v0/factor;
        }
        else
        {
            p_value.x=y1/factor;
            p_value.y=u0/factor;
            p_value.z=v0/factor;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_NV12)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x/2)*2;
        p_value.x = *(src+p_pos.x*width+p_pos.y);
        p_value.y = *(src +nv_step+ nv_index);
        p_value.z = *(src +nv_step+ nv_index+1);
        p_value.a=0xff;

    }
    else if(yuv_format==IMAGE_FORMAT_NV21)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x/2)*2;
        p_value.x = *(src+p_pos.x*width+p_pos.y);
        p_value.z = *(src +nv_step+ nv_index);
        p_value.y = *(src +nv_step+ nv_index+1);
        p_value.a=0xff;
    }
    else if(yuv_format==IMAGE_FORMAT_YV12)
    {
        int nv_index = (p_pos.y / 2) * width/2 + (p_pos.x/2)*2;
        p_value.x = *(src+p_pos.x*width+p_pos.y);
        p_value.z = *(src +width * height+ nv_index);
        p_value.y = *(src +width * height+width * height/4+ nv_index);
        p_value.a=0xff;
    }
    else if(yuv_format==IMAGE_FORMAT_I420)
    {
        int nv_index = (p_pos.y / 2) * width/2 + (p_pos.x/2)*2;
        p_value.x = *(src+p_pos.x*width+p_pos.y);
        p_value.y = *(src +width * height+ nv_index);
        p_value.z = *(src +width * height+width * height/4+ nv_index);
        p_value.a=0xff;
    }
    else if(yuv_format==IMAGE_FORMAT_I010)
    {
        int nv_index = (p_pos.y / 2) * width/2 + (p_pos.x/2)*2;
        unsigned char tfy0 = *(src+p_pos.x*width+p_pos.y);
        unsigned char tfy1 = *(src+p_pos.x*width+p_pos.y+1);

        unsigned char tfu0 = *(src +width * height+ nv_index);
        unsigned char tfu1 = *(src +width * height+ nv_index+1);

        unsigned char tfv0 = *(src +width * height+width * height/4+ nv_index);
        unsigned char tfv1 = *(src +width * height+width * height/4+ nv_index+1);
        unsigned short fy0=tfy0,fy1=tfy1,fu0=tfu0,fu1=tfu1,fv0=tfv0,fv1=tfv1;
        unsigned short y0=(fy0<<8)+fy1;
        unsigned short u0=(fu0<<8)+fu1;
        unsigned short v0=(fv0<<8)+fv1;
        float factor=(pow(2,10)-1)/(pow(2,8)-1);
        p_value.x=y0/factor;
        p_value.y=u0/factor;
        p_value.z=v0/factor;
        p_value.a=0xff;
    }
    else if(yuv_format==IMAGE_FORMAT_422V)
    {
        int index=p_pos.x/2;
        p_value.x=*(src+p_pos.x*width+p_pos.y);
        p_value.z=*(src+width*height+index*width+p_pos.y);
        p_value.y=*(src+width*height+width*height/2+index*width+p_pos.y);
        p_value.a=0xff;

    }
    else if(yuv_format==IMAGE_FORMAT_NV11)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width/2 + (p_pos.x/4)*2;
        p_value.x = *(src+p_pos.x*width+p_pos.y);
        p_value.y = *(src +nv_step+ nv_index);
        p_value.z = *(src +nv_step+ nv_index+1);
        p_value.a=0xff;

    }
    else if(yuv_format==IMAGE_FORMAT_411P)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width/4 + (p_pos.x/4);
        p_value.x = *(src+p_pos.x*width+p_pos.y);
        p_value.y = *(src +nv_step+ nv_index);
        p_value.z = *(src +nv_step+nv_step/4+nv_index);
        p_value.a=0xff;

    }
    else
    {
        printf("not supported yuv format \n");
        return -1;
    }
    return 0;
}
int set_rgb_value_by_format(unsigned char* src,int width,int height,pix_value& p_value,pix_pos& p_pos,int rgb_format)
{
    if( rgb_format==IMAGE_FORMAT_RGBA || rgb_format== IMAGE_FORMAT_RGBX)
    {
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        *(pix_ptr)=p_value.x;
        *(pix_ptr+1)=p_value.y;
        *(pix_ptr+2)=p_value.z;
        *(pix_ptr+3)=p_value.a;
    }
    else if(rgb_format== IMAGE_FORMAT_BGRA ||rgb_format== IMAGE_FORMAT_BGRX)
    {
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        *(pix_ptr+2)=p_value.x;
        *(pix_ptr+1)=p_value.y;
        *(pix_ptr)=p_value.z;
        *(pix_ptr+3)=p_value.a;
    }
    else  if(rgb_format== IMAGE_FORMAT_ABGR ||rgb_format== IMAGE_FORMAT_XBGR)
    {
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        *(pix_ptr+3)=p_value.x;
        *(pix_ptr+2)=p_value.y;
        *(pix_ptr+1)=p_value.z;
        *(pix_ptr)=p_value.a;
    }
    else if( rgb_format== IMAGE_FORMAT_ARGB ||rgb_format== IMAGE_FORMAT_XRGB)
    {
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        *(pix_ptr+1)=p_value.x;
        *(pix_ptr+2)=p_value.y;
        *(pix_ptr+3)=p_value.z;
        *(pix_ptr)=p_value.a;
    }
    else if(rgb_format== IMAGE_FORMAT_RGBP)
    {
        unsigned char* pix_ptr_r=src+p_pos.x*width+p_pos.y;
        unsigned char* pix_ptr_g=pix_ptr_r+width*height+p_pos.x*width+p_pos.y;
        unsigned char* pix_ptr_b=pix_ptr_g+width*height*2+p_pos.x*width+p_pos.y;
        *pix_ptr_r=p_value.x;
        *pix_ptr_g=p_value.y;
        *pix_ptr_b=p_value.z;
    }
    else if(rgb_format== IMAGE_FORMAT_BGRP)
    {
        unsigned char* pix_ptr_b=src+p_pos.x*width+p_pos.y;
        unsigned char* pix_ptr_g=pix_ptr_b+width*height+p_pos.x*width+p_pos.y;
        unsigned char* pix_ptr_r=pix_ptr_g+width*height*2+p_pos.x*width+p_pos.y;
        *pix_ptr_r=p_value.x;
        *pix_ptr_g=p_value.y;
        *pix_ptr_b=p_value.z;
    }
    else if(rgb_format== IMAGE_FORMAT_AR30)
    {
        float factor_xyz=(pow(2,8)-1)/(pow(2,10)-1);
        float factor_a=(pow(2,8)-1)/(pow(2,2)-1);
        unsigned short tr=p_value.x/factor_xyz;
        unsigned short tg=p_value.y/factor_xyz;
        unsigned short tb=p_value.z/factor_xyz;
        unsigned short ta=p_value.a/factor_a;
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        unsigned char* pix_ptr_a=pix_ptr;
        unsigned char* pix_ptr_r=pix_ptr+1;
        unsigned char* pix_ptr_g=pix_ptr+2;
        unsigned char* pix_ptr_b=pix_ptr+3;
        *pix_ptr_a=((ta&0x03)<<6)+((tr&0x3f0)>>4);
        *pix_ptr_r=((tr&0x0f)<<4)+((tg&0x3c0)>>6);
        *pix_ptr_g=((tg&0x3f)>>2)+((tb&0x300)>>8);
        *pix_ptr_b=tb&0xff;
    }
    else if(rgb_format== IMAGE_FORMAT_AB30)
    {
        float factor_xyz=(pow(2,8)-1)/(pow(2,10)-1);
        float factor_a=(pow(2,8)-1)/(pow(2,2)-1);
        unsigned short tr=p_value.x/factor_xyz;
        unsigned short tg=p_value.y/factor_xyz;
        unsigned short tb=p_value.z/factor_xyz;
        unsigned short ta=p_value.a/factor_a;
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        unsigned char* pix_ptr_a=pix_ptr;
        unsigned char* pix_ptr_r=pix_ptr+1;
        unsigned char* pix_ptr_g=pix_ptr+2;
        unsigned char* pix_ptr_b=pix_ptr+3;
        *pix_ptr_a=((ta&0x03)<<6)+((tb&0x3f0)>>4);
        *pix_ptr_b=((tb&0x0f)<<4)+((tg&0x3c0)>>6);
        *pix_ptr_g=((tg&0x3f)>>2)+((tr&0x300)>>8);
        *pix_ptr_r=tr&0xff;
    }
    else if(rgb_format== IMAGE_FORMAT_RGB565)
    {
        float factor_f=(pow(2,8)-1)/(pow(2,5)-1);
        float factor_s=(pow(2,8)-1)/(pow(2,6)-1);
        unsigned short tr=p_value.x/factor_f;
        unsigned short tg=p_value.y/factor_s;
        unsigned short tb=p_value.z/factor_f;
        int pix_stride=2;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        unsigned char* pix_ptr_f=pix_ptr;
        unsigned char* pix_ptr_s=pix_ptr+1;
        *pix_ptr_f=((tr&0x1f)<<3)+((tg&0x38)>>3);
        *pix_ptr_s=((tg&0x07)<<5)+(tb&0x1f);
    }
    else if(rgb_format== IMAGE_FORMAT_BGR565)
    {
        float factor_f=(pow(2,8)-1)/(pow(2,5)-1);
        float factor_s=(pow(2,8)-1)/(pow(2,6)-1);
        unsigned short tr=p_value.x/factor_f;
        unsigned short tg=p_value.y/factor_s;
        unsigned short tb=p_value.z/factor_f;
        int pix_stride=2;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        unsigned char* pix_ptr_f=pix_ptr;
        unsigned char* pix_ptr_s=pix_ptr+1;
        *pix_ptr_f=((tb&0x1f)<<3)+((tg&0x38)>>3);
        *pix_ptr_s=((tg&0x07)<<5)+(tr&0x1f);
    }
    else
    {
        LOGE("not supported rgb format \n");
        return -1;
    }
    return 0;
}
int yuv_to_rgb(unsigned char* yuv,int yuv_format,unsigned char* rgb,int rgb_format,int width, int height)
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
    for (int i = 0; i < height; i++)
        for (int j = 0; j < width; j++)
    {
        pix_pos p_pos={i,j};
        pix_value p_get_value;
        if(get_yuv_value_by_format(yuv,width,height,p_get_value,p_pos,yuv_format))
        {
           LOGE("get yuv value by format failed");
           return -1;
        }
        r = MAX (0, MIN (255, (yuv_y[p_get_value.x]+yuv_v1[p_get_value.z])>>BITS_TRANSFER));   //R value
        b = MAX (0, MIN (255, (yuv_y[p_get_value.x]-yuv_u1[p_get_value.y]-yuv_v2[p_get_value.z])>>BITS_TRANSFER));   //B value
        g = MAX (0, MIN (255, (yuv_y[p_get_value.x]+yuv_u2[p_get_value.y])>>BITS_TRANSFER)); //G value
        a = p_get_value.a;
        pix_value p_set_value={r,g,b,a};
        if(set_rgb_value_by_format(rgb,width,height,p_set_value,p_pos,rgb_format))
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

