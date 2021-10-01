#include "rgb2yuv.h"

static char rgb_yr[256], rgb_yg[256], rgb_yb[256];
static char rgb_ur[256], rgb_ug[256], rgb_ub[256];
static char rgb_vr[256], rgb_vg[256], rgb_vb[256];


static int init_rgb_to_yuv_table_flag=0;
void init_rgb_to_yuv_table()
{
    // Y = 16  + 0.257 * R + 0.504 * g + 0.098 * b
    // Cb = 128 - 0.148 * R - 0.291 * g + 0.439 * b
    // Cr = 128 + 0.439 * R - 0.368 * g - 0.071 * b
    // it can almostly equal to:
    // Y = (6144  + 263 * R + 516 * g + 100 * b)/1024
    // Cb = (131072 - 152 * R - 298 * g + 450 * b)/1024
    // Cr = (131072 + 450 * R - 377 * g - 72 * b)/1024
    int i;

    for (i = 0; i < 256; i++)
    {

        rgb_yr[i] = (263*i+6144)>>10;
        rgb_ur[i] = (131072-152*i)>>10;
        rgb_vr[i] = (131072+450*i)>>10;
        rgb_yg[i] = (516*i)>>10;
        rgb_ug[i] =  (298*i)>>10;
        rgb_vg[i] =  (377*i)>>10;
        rgb_yb[i] = (100*i)>>10;
        rgb_ub[i] = (450*i)>>10;
        rgb_vb[i] = (72*i)>>10;
    }
}

int set_yuv_value_by_format(unsigned char* src,int width,int height,pix_value& p_value,pix_pos& p_pos,int yuv_format)
{
    if(yuv_format==IMAGE_FORMAT_YUV)
    {
        int pix_stride=3;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride)=p_value.x;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+1)=p_value.y;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+2)=p_value.z;
    }
    else if(yuv_format==IMAGE_FORMAT_AYUV)
    {
        int pix_stride=4;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride)=p_value.x;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+1)=p_value.y;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+2)=p_value.z;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+3)=p_value.a;
    }
    else if(yuv_format==IMAGE_FORMAT_YUY2)
    {
        int pix_stride=2;
        if(p_pos.y%2)
        {
            *(src+(p_pos.x*width+p_pos.y)*pix_stride)=p_value.x;
            *(src+(p_pos.x*width+p_pos.y)*pix_stride+1)=p_value.y;
        }
        else
        {
            *(src+(p_pos.x*width+p_pos.y)*pix_stride)=p_value.x;
            *(src+(p_pos.x*width+p_pos.y)*pix_stride+1)=p_value.z;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_444P)
    {
        *(src+p_pos.x*width+p_pos.y)=p_value.x;
        *(src+width*height+p_pos.x*width+p_pos.y)=p_value.y;
        *(src+width*height*2+p_pos.x*width+p_pos.y)=p_value.z;
    }
    else if(yuv_format==IMAGE_FORMAT_YV24)
    {
        *(src+p_pos.x*width+p_pos.y)=p_value.x;
        *(src+width*height+p_pos.x*width+p_pos.y)=p_value.z;
        *(src+width*height*2+p_pos.x*width+p_pos.y)=p_value.y;
    }
    else if(yuv_format==IMAGE_FORMAT_YV32)
    {
        *(src+p_pos.x*width+p_pos.y)=p_value.x;
        *(src+width*height+p_pos.x*width+p_pos.y)=p_value.z;
        *(src+width*height*2+p_pos.x*width+p_pos.y)=p_value.y;
        *(src+width*height*3+p_pos.x*width+p_pos.y)=p_value.a;
    }
    else if(yuv_format==IMAGE_FORMAT_Y410)
    {
        int pix_stride=4;
        float factor=(pow(2,8)-1)/(pow(2,10)-1);
        float factor_a=(pow(2,8)-1)/(pow(2,2)-1);
        unsigned short sa=p_value.a/factor_a;
        unsigned short sz=p_value.z/factor;
        unsigned short sx=p_value.x/factor;
        unsigned short sy=p_value.y/factor;

        unsigned char a=(sa<<6)+((sz&0x3f0)>>4);
        unsigned char z=((sz&0x0f)<<4)+((sx&0x3c)>>6);
        unsigned char x=((sx&0x3f)<<2)+((sy&0x300)>>8);
        unsigned char y=sy&0xff;

        *(src+(p_pos.x*width+p_pos.y)*pix_stride)=a;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+1)=z;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+2)=x;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+3)=y;
    }
    else if(yuv_format==IMAGE_FORMAT_Y416)
    {
        int pix_stride=8;
        float factor=(pow(2,8)-1)/(pow(2,16)-1);
        unsigned short a=p_value.a/factor;
        unsigned short z=p_value.z/factor;
        unsigned short x=p_value.x/factor;
        unsigned short y=p_value.y/factor;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride)=a&0xff00;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+1)=a&0xff;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+2)=z&0xff00;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+3)=z&0xff;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+4)=x&0xff00;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+5)=x&0xff;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+6)=y&0xff00;
        *(src+(p_pos.x*width+p_pos.y)*pix_stride+7)=y&0xff;
    }

    else if(yuv_format==IMAGE_FORMAT_YUY2)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char* y0=(src+(p_pos.x*width+index)*pix_stride);
        unsigned char* u0=(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char* y1=(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char* v1=(src+(p_pos.x*width+index)*pix_stride+3);
        if(p_pos.y%2==0)
        {
            *y0=p_value.x;
            *u0=p_value.y;
        }
        else
        {
            *y1=p_value.x;
            *v1=p_value.z;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_VYUY)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char* v0=(src+(p_pos.x*width+index)*pix_stride);
        unsigned char* y0=(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char* u1=(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char* y1=(src+(p_pos.x*width+index)*pix_stride+3);
        if(p_pos.y%2==0)
        {
            *y0=p_value.x;
            *v0=p_value.z;
        }
        else
        {
            *y1=p_value.x;
            *u1=p_value.y;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_YVYU)
    {
        int pix_stride=4;
        int index=p_pos.y/2;
        unsigned char* y0=(src+(p_pos.x*width+index)*pix_stride);
        unsigned char* v0=(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char* y1=(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char* u1=(src+(p_pos.x*width+index)*pix_stride+3);
        if(p_pos.y%2==0)
        {
            *y0=p_value.x;
            *v0=p_value.z;
        }
        else
        {
            *y1=p_value.x;
            *u1=p_value.y;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_P208)
    {
        int pix_stride=2;
        int index=p_pos.y/2;
        unsigned char* y=(src+p_pos.x*width+p_pos.y);
        unsigned char* u=(src+width*height+p_pos.x*width+index*pix_stride);
        unsigned char* v=(src+width*height+p_pos.x*width+index*pix_stride+1);
        *y=p_value.x;
        *u=p_value.y;
        *v=p_value.z;
    }
    else if(yuv_format==IMAGE_FORMAT_422H)
    {
        int index=p_pos.x/2;
        unsigned char* y=(src+p_pos.x*width+p_pos.y);
        unsigned char* u=(src+width*height+p_pos.x*width/2+index);
        unsigned char* v=(src+width*height+width*height/2+p_pos.x*width/2+index);
        *y=p_value.x;
        *u=p_value.y;
        *v=p_value.z;

    }
    else if(yuv_format==IMAGE_FORMAT_Y210)
    {
        int pix_stride=2;
        int index=p_pos.y/2;
        unsigned char *tfx0=(src+(p_pos.x*width+index)*pix_stride);
        unsigned char *tfx1=(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char *tfy0=(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char *tfy1=(src+(p_pos.x*width+index)*pix_stride+3);

        float factor=(pow(2,10)-1)/(pow(2,8)-1);
        unsigned short y=p_value.x;
        unsigned short u=p_value.y;
        unsigned short v=p_value.z;
        y*=factor;
        u*=factor;
        v*=factor;
        if(p_pos.y%2)
        {
          *tfx0=y&0xff00;
          *tfx1=y&0xc0;
          *tfy0=u&0xff00;
          *tfy1=u&0xc0;
        }
        else
        {
            *tfx0=y&0xff00;
            *tfx1=y&0xc0;
            *tfy0=v&0xff00;
            *tfy1=v&0xc0;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_Y216)
    {
        int pix_stride=2;
        int index=p_pos.y/2;
        unsigned char *tfx0=(src+(p_pos.x*width+index)*pix_stride);
        unsigned char *tfx1=(src+(p_pos.x*width+index)*pix_stride+1);
        unsigned char *tfy0=(src+(p_pos.x*width+index)*pix_stride+2);
        unsigned char *tfy1=(src+(p_pos.x*width+index)*pix_stride+3);

        float factor=(pow(2,16)-1)/(pow(2,8)-1);
        unsigned short y=p_value.x;
        unsigned short u=p_value.y;
        unsigned short v=p_value.z;
        y*=factor;
        u*=factor;
        v*=factor;
        if(p_pos.y%2)
        {
          *tfx0=y&0xff00;
          *tfx1=y&0xff;
          *tfy0=u&0xff00;
          *tfy1=u&0xff;
        }
        else
        {
            *tfx0=y&0xff00;
            *tfx1=y&0xff;
            *tfy0=v&0xff00;
            *tfy1=v&0xff;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_422H)
    {
        int index=p_pos.y/2;
        unsigned char *y=(src+p_pos.x*width+p_pos.y);
        unsigned char *u=(src+width*height+p_pos.x*width+index);
        unsigned char *v=(src+width*height+width*height/2+p_pos.x*width+index);
        if(p_pos.y%2)
        {
          *y=p_value.x;
          *u=p_value.y;
        }
        else
        {
            *y=p_value.x;
            *v=p_value.z;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_P010)
    {
        int pix_stride=1;
        int uv_stride=width*height;

        unsigned char* tfx0=(src+(p_pos.x*width)*pix_stride);
        unsigned char* tfx1=(src+(p_pos.x*width)*pix_stride+1);
        unsigned char *tfy0=(src+uv_stride+(p_pos.x*width+p_pos.y)*pix_stride+1);
        unsigned char *tfy1=(src+uv_stride+(p_pos.x*width+p_pos.y)*pix_stride+2);

        float factor=(pow(2,10)-1)/(pow(2,8)-1);
        unsigned short y=p_value.x;
        unsigned short u=p_value.y;
        unsigned short v=p_value.z;
        y*=factor;
        u*=factor;
        v*=factor;
        *tfx0=y&0xff00;
        *tfx1=y&0xc0;
        if(p_pos.y%2)
        {
            *tfy0=u&0xff00;
            *tfy1=u&0xc0;
        }
        else
        {
            *tfy0=v&0xff00;
            *tfy1=v&0xc0;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_P016)
    {
        int pix_stride=1;
        int uv_stride=width*height;

        unsigned char* tfx0=(src+(p_pos.x*width)*pix_stride);
        unsigned char* tfx1=(src+(p_pos.x*width)*pix_stride+1);
        unsigned char *tfy0=(src+uv_stride+(p_pos.x*width+p_pos.y)*pix_stride+1);
        unsigned char *tfy1=(src+uv_stride+(p_pos.x*width+p_pos.y)*pix_stride+2);

        float factor=(pow(2,16)-1)/(pow(2,8)-1);
        unsigned short y=p_value.x;
        unsigned short u=p_value.y;
        unsigned short v=p_value.z;
        y*=factor;
        u*=factor;
        v*=factor;
        *tfx0=y&0xff00;
        *tfx1=y&0xc0;
        if(p_pos.y%2)
        {
            *tfy0=u&0xff00;
            *tfy1=u&0xff;
        }
        else
        {
            *tfy0=v&0xff00;
            *tfy1=v&0xff;
        }
    }
    else if(yuv_format==IMAGE_FORMAT_NV12)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x/2)*2;
        unsigned char* y= (src+p_pos.x*width+p_pos.y);
        unsigned char* u= (src +nv_step+ nv_index);
        unsigned char* v= (src +nv_step+ nv_index+1);
        *y=p_value.x;
        *u=p_value.y;
        *v=p_value.z;
    }
    else if(yuv_format==IMAGE_FORMAT_NV21)
    {
        const int nv_step = width * height;
        int nv_index = (p_pos.y / 2) * width + (p_pos.x/2)*2;
        unsigned char* y= (src+p_pos.x*width+p_pos.y);
        unsigned char* v= (src +nv_step+ nv_index);
        unsigned char* u= (src +nv_step+ nv_index+1);
        *y=p_value.x;
        *u=p_value.y;
        *v=p_value.z;
    }
    else if(yuv_format==IMAGE_FORMAT_YV12)
    {
        int nv_index = (p_pos.y / 2) * width/2 + (p_pos.x/2)*2;
        unsigned char* y = (src+p_pos.x*width+p_pos.y);
        unsigned char* u = (src +width * height+ nv_index);
        unsigned char* v = (src +width * height+width * height/4+ nv_index);
        *y=p_value.x;
        *u=p_value.y;
        *v=p_value.z;
    }
    else if(yuv_format==IMAGE_FORMAT_I420)
    {
        int nv_index = (p_pos.y / 2) * width/2 + (p_pos.x/2)*2;
        unsigned char* y = (src+p_pos.x*width+p_pos.y);
        unsigned char* v = (src +width * height+ nv_index);
        unsigned char* u = (src +width * height+width * height/4+ nv_index);
        *y=p_value.x;
        *u=p_value.y;
        *v=p_value.z;
    }
    else if(yuv_format==IMAGE_FORMAT_I010)
    {
        int nv_index = (p_pos.y / 2) * width/2 + (p_pos.x/2)*2;
        unsigned char* y0 = (src+p_pos.x*width+p_pos.y);
        unsigned char* y1 = (src+p_pos.x*width+p_pos.y+1);
        unsigned char* u0 = (src +width * height+ nv_index);
        unsigned char* u1 = (src +width * height+ nv_index+1);
        unsigned char* v0 = (src +width * height+width * height/4+ nv_index);
        unsigned char* v1 = (src +width * height+width * height/4+ nv_index+1);

        float factor=(pow(2,16)-1)/(pow(2,8)-1);
        unsigned short y=p_value.x;
        unsigned short u=p_value.y;
        unsigned short v=p_value.z;
        y*=factor;
        u*=factor;
        v*=factor;
        *y0=y&0xff00;
        *y1=y&0xc0;
        *u0=u&0xff00;
        *u1=u&0xc0;
        *v0=v&0xff00;
        *v1=v&0xc0;
    }
    else if(yuv_format==IMAGE_FORMAT_422V)
    {
        int index=p_pos.x/4;
        unsigned char* y=(src+p_pos.y*width+p_pos.x);
        unsigned char* u=(src+width*height+index*width+index);
        unsigned char* v=(src+width*height+width*height/2+index*width+index);
        *y=p_value.x;
        *u=p_value.y;
        *v=p_value.z;
    }
    else if(yuv_format==IMAGE_FORMAT_NV11)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width/2 + (p_pos.x/4)*2;
        unsigned char* y = (src+p_pos.x*width+p_pos.y);
        unsigned char* u= (src +nv_step+ nv_index);
        unsigned char* v = (src +nv_step+ nv_index+1);
        *y=p_value.x;
        *u=p_value.y;
        *v=p_value.z;

    }
    else if(yuv_format==IMAGE_FORMAT_411P)
    {
        const int nv_step = width * height;
        int nv_index = p_pos.y * width/4 + (p_pos.x/4);
        unsigned char* y = (src+p_pos.x*width+p_pos.y);
        unsigned char* u = (src +nv_step+ nv_index);
        unsigned char* v = (src +nv_step+nv_step/4+nv_index);
        *y=p_value.x;
        *u=p_value.y;
        *v=p_value.z;
    }
    else
    {
        printf("not supported yuv format \n");
        return -1;
    }
    return 0;
}
int get_rgb_value_by_format(unsigned char* src,int width,int height,pix_value& p_value,pix_pos& p_pos,int rgb_format)
{
    if( rgb_format==IMAGE_FORMAT_RGBA || rgb_format== IMAGE_FORMAT_RGBX)
    {
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        p_value.x=*(pix_ptr);
        p_value.y=*(pix_ptr+1);
        p_value.z=*(pix_ptr+2);
        p_value.a=*(pix_ptr+3);
    }
    else if(rgb_format== IMAGE_FORMAT_BGRA ||rgb_format== IMAGE_FORMAT_BGRX)
    {
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        p_value.x=*(pix_ptr+2);
        p_value.y=*(pix_ptr+1);
        p_value.z=*(pix_ptr);
        p_value.a=*(pix_ptr+3);
    }
    else  if(rgb_format== IMAGE_FORMAT_ABGR ||rgb_format== IMAGE_FORMAT_XBGR)
    {
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        p_value.x=*(pix_ptr+3);
        p_value.y=*(pix_ptr+2);
        p_value.z=*(pix_ptr+1);
        p_value.a=*(pix_ptr);
    }
    else if( rgb_format== IMAGE_FORMAT_ARGB ||rgb_format== IMAGE_FORMAT_XRGB)
    {
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        p_value.x=*(pix_ptr+1);
        p_value.y=*(pix_ptr+2);
        p_value.z=*(pix_ptr+3);
        p_value.a=*(pix_ptr);
    }
    else if(rgb_format== IMAGE_FORMAT_RGBP)
    {
        unsigned char* pix_ptr_r=src+p_pos.x*width+p_pos.y;
        unsigned char* pix_ptr_g=pix_ptr_r+width*height+p_pos.x*width+p_pos.y;
        unsigned char* pix_ptr_b=pix_ptr_g+width*height*2+p_pos.x*width+p_pos.y;
        p_value.x=*pix_ptr_r;
        p_value.y=*pix_ptr_g;
        p_value.z=*pix_ptr_b;
    }
    else if(rgb_format== IMAGE_FORMAT_BGRP)
    {
        unsigned char* pix_ptr_b=src+p_pos.x*width+p_pos.y;
        unsigned char* pix_ptr_g=pix_ptr_b+width*height+p_pos.x*width+p_pos.y;
        unsigned char* pix_ptr_r=pix_ptr_g+width*height*2+p_pos.x*width+p_pos.y;
        p_value.x=*pix_ptr_r;
        p_value.y=*pix_ptr_g;
        p_value.z=*pix_ptr_b;
    }
    else if(rgb_format== IMAGE_FORMAT_AR30)
    {
        float factor_xyz=(pow(2,8)-1)/(pow(2,10)-1);
        float factor_a=(pow(2,8)-1)/(pow(2,2)-1);
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        unsigned char sa=*pix_ptr;
        unsigned char sr=*(pix_ptr+1);
        unsigned char sg=*(pix_ptr+2);
        unsigned char sb=*(pix_ptr+3);
        unsigned short a=sa,r=sr,g=sg,b=sb;
        unsigned short ta=(a&0xc0)>>6;
        unsigned short tr=((a&0x3f)<<4)+((r&0xf0)>>4);
        unsigned short tg=((r&0x0f)<<6)+((g&0xfc)>>2);
        unsigned short tb=((g&0x03)<<8)+b;
        p_value.x=tr/factor_xyz;
        p_value.y=tg/factor_xyz;
        p_value.z=tb/factor_xyz;
        p_value.a=ta/factor_a;
    }
    else if(rgb_format== IMAGE_FORMAT_AB30)
    {
        float factor_xyz=(pow(2,8)-1)/(pow(2,10)-1);
        float factor_a=(pow(2,8)-1)/(pow(2,2)-1);
        int pix_stride=4;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        unsigned char sa=*pix_ptr;
        unsigned char sb=*(pix_ptr+1);
        unsigned char sg=*(pix_ptr+2);
        unsigned char sr=*(pix_ptr+3);
        unsigned short a=sa,r=sr,g=sg,b=sb;
        unsigned short ta=(a&0xc0)>>6;
        unsigned short tb=((a&0x3f)<<4)+((b&0xf0)>>4);
        unsigned short tg=((b&0x0f)<<6)+((g&0xfc)>>2);
        unsigned short tr=((g&0x03)<<8)+r;
        p_value.x=tr/factor_xyz;
        p_value.y=tg/factor_xyz;
        p_value.z=tb/factor_xyz;
        p_value.a=ta/factor_a;
    }
    else if(rgb_format== IMAGE_FORMAT_RGB565)
    {
        float factor_f=(pow(2,8)-1)/(pow(2,5)-1);
        float factor_s=(pow(2,8)-1)/(pow(2,6)-1);
        int pix_stride=2;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        unsigned char pix_ptr_f=*pix_ptr;
        unsigned char pix_ptr_s=*(pix_ptr+1);
        unsigned short f=pix_ptr_f,s=pix_ptr_s;
        unsigned short tr=((f&0xf8)>>3);
        unsigned short tg=((f&0x07)<<3)+((s&0xd0)>>5);
        unsigned short tb=s&0x1f;
        p_value.x=tr/factor_f;
        p_value.y=tg/factor_s;
        p_value.z=tb/factor_f;
        p_value.a=0xff;
    }
    else if(rgb_format== IMAGE_FORMAT_BGR565)
    {
        float factor_f=(pow(2,8)-1)/(pow(2,5)-1);
        float factor_s=(pow(2,8)-1)/(pow(2,6)-1);
        int pix_stride=2;
        unsigned char* pix_ptr=src+(p_pos.x*width+p_pos.y)*pix_stride;
        unsigned char pix_ptr_f=*pix_ptr;
        unsigned char pix_ptr_s=*(pix_ptr+1);
        unsigned short f=pix_ptr_f,s=pix_ptr_s;
        unsigned short tb=((f&0xf8)>>3);
        unsigned short tg=((f&0x07)<<3)+((s&0xd0)>>5);
        unsigned short tr=s&0x1f;
        p_value.x=tr/factor_f;
        p_value.y=tg/factor_s;
        p_value.z=tb/factor_f;
        p_value.a=0xff;
    }
    else
    {
        printf("not supported rgb format \n");
        return -1;
    }
    return 0;
}
int rgb_to_yuv(unsigned char* rgb,int rgb_format,unsigned char* yuv,int yuv_format,int width, int height)
{
    unsigned char y, u, v, a;

    if (init_rgb_to_yuv_table_flag == 0)
    {
        init_rgb_to_yuv_table();
        init_rgb_to_yuv_table_flag = 1;
    }
    for (int i = 0; i < width; i++)
        for (int j = 0; j < height; j++)
    {
        pix_pos p_pos={i,j};
        pix_value p_get_value;
        if(get_rgb_value_by_format(yuv,width,height,p_get_value,p_pos,yuv_format))
        {
           printf("get yuv value by format failed \n");
           return -1;
        }
        y = MAX (0, MIN (255, (rgb_yr[p_get_value.x]+rgb_yg[p_get_value.y]+rgb_yb[p_get_value.z])));   //R value
        u = MAX (0, MIN (255, (rgb_ur[p_get_value.x]-rgb_ug[p_get_value.y]+rgb_ub[p_get_value.z])));   //B value
        v = MAX (0, MIN (255, (rgb_vr[p_get_value.x]-rgb_vg[p_get_value.y]-rgb_vb[p_get_value.z]))); //G value
        a = p_get_value.a;
        pix_value p_set_value={y,u,v,a};
        if(set_yuv_value_by_format(rgb,width,height,p_set_value,p_pos,rgb_format))
        {
           printf("set rgb value by format failed \n");
           return -1;
        }
    }
    return 0;
}
