#include "imagescale.h"

static float a = -0.5;//BiCubic基函数
void getW_x(float w_x[4],float x){
    int X = (int)x;
    float stemp_x[4];
    stemp_x[0] = 1 + (x - X);
    stemp_x[1] = x - X;
    stemp_x[2] = 1 - (x - X);
    stemp_x[3] = 2 - (x - X);

    w_x[0] = a*fabs(stemp_x[0] * stemp_x[0] * stemp_x[0]) - 5 * a*stemp_x[0] * stemp_x[0] + 8 * a*fabs(stemp_x[0]) - 4 * a;
    w_x[1] = (a + 2)*fabs(stemp_x[1] * stemp_x[1] * stemp_x[1]) - (a + 3)*stemp_x[1] * stemp_x[1] + 1;
    w_x[2] = (a + 2)*fabs(stemp_x[2] * stemp_x[2] * stemp_x[2]) - (a + 3)*stemp_x[2] * stemp_x[2] + 1;
    w_x[3] = a*fabs(stemp_x[3] * stemp_x[3] * stemp_x[3]) - 5 * a*stemp_x[3] * stemp_x[3] + 8 * a*fabs(stemp_x[3]) - 4 * a;
}
void getW_y(float w_y[4], float y){
    int Y = (int)y;
    float stemp_y[4];
    stemp_y[0] = 1.0 + (y - Y);
    stemp_y[1] = y - Y;
    stemp_y[2] = 1 - (y - Y);
    stemp_y[3] = 2 - (y - Y);

    w_y[0] = a*fabs(stemp_y[0] * stemp_y[0] * stemp_y[0]) - 5 * a*stemp_y[0] * stemp_y[0] + 8 * a*fabs(stemp_y[0]) - 4 * a;
    w_y[1] = (a + 2)*fabs(stemp_y[1] * stemp_y[1] * stemp_y[1]) - (a + 3)*stemp_y[1] * stemp_y[1] + 1;
    w_y[2] = (a + 2)*fabs(stemp_y[2] * stemp_y[2] * stemp_y[2]) - (a + 3)*stemp_y[2] * stemp_y[2] + 1;
    w_y[3] = a*fabs(stemp_y[3] * stemp_y[3] * stemp_y[3]) - 5 * a*stemp_y[3] * stemp_y[3] + 8 * a*fabs(stemp_y[3]) - 4 * a;
}


int image_scale(unsigned char* src,unsigned int srcwidth,unsigned int srcheight,unsigned char* dst,unsigned int dstwidth,unsigned int dstheight,int format)
{
    LOG_CHECK_COND_RETURN((dstwidth%2),-1,"dst data width is odd");
    LOG_CHECK_COND_RETURN((dstheight%2),-1,"dst data height is odd");
    LOG_CHECK_COND_RETURN((srcwidth%2),-1,"src data width is odd");
    LOG_CHECK_COND_RETURN((srcheight%2),-1,"src data height is odd");
    for (unsigned int i = 2; i < dstwidth-4; i++){
        for (unsigned int j = 2; j < dstheight-4; j++){
            //放大后的图像的像素位置相对于源图像的位置
            float x = i*(srcwidth/ dstwidth);
            float y = j*(srcheight / dstheight);
            float w_x[4], w_y[4];//行列方向的加权系数
            getW_x(w_x, x);
            getW_y(w_y, y);
            PixValue src_value,dst_value;
            PixPos p_pos={i,j};
            for (int s = 0; s <= 3; s++){
                for (int t = 0; t <= 3; t++){
                    PixPos p_pos={(unsigned int)(x) + s - 1, (unsigned int)(y) + t - 1};
                    getPixValueByFormat(src,srcwidth,srcheight,src_value,p_pos,format);
                    dst_value.x+=src_value.x*w_x[s] * w_y[t];
                    dst_value.y+=src_value.y*w_x[s] * w_y[t];
                    dst_value.z+=src_value.z*w_x[s] * w_y[t];
                }
            }
            setPixValueByFormat(dst,dstwidth,dstheight,dst_value,p_pos,format);
        }
    }
    return 0;
}
