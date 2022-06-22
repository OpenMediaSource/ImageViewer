#include "imagerotate.h"

static float a = -0.5;//BiCubic基函数
void getW_x(double w_x[4],double x){
    int X = (int)x;
    double stemp_x[4];
    stemp_x[0] = 1 + (x - X);
    stemp_x[1] = x - X;
    stemp_x[2] = 1 - (x - X);
    stemp_x[3] = 2 - (x - X);

    w_x[0] = a*fabs(stemp_x[0] * stemp_x[0] * stemp_x[0]) - 5 * a*stemp_x[0] * stemp_x[0] + 8 * a*fabs(stemp_x[0]) - 4 * a;
    w_x[1] = (a + 2)*fabs(stemp_x[1] * stemp_x[1] * stemp_x[1]) - (a + 3)*stemp_x[1] * stemp_x[1] + 1;
    w_x[2] = (a + 2)*fabs(stemp_x[2] * stemp_x[2] * stemp_x[2]) - (a + 3)*stemp_x[2] * stemp_x[2] + 1;
    w_x[3] = a*fabs(stemp_x[3] * stemp_x[3] * stemp_x[3]) - 5 * a*stemp_x[3] * stemp_x[3] + 8 * a*fabs(stemp_x[3]) - 4 * a;
}
void getW_y(double w_y[4], double y){
    int Y = (int)y;
    double stemp_y[4];
    stemp_y[0] = 1.0 + (y - Y);
    stemp_y[1] = y - Y;
    stemp_y[2] = 1 - (y - Y);
    stemp_y[3] = 2 - (y - Y);

    w_y[0] = a*fabs(stemp_y[0] * stemp_y[0] * stemp_y[0]) - 5 * a*stemp_y[0] * stemp_y[0] + 8 * a*fabs(stemp_y[0]) - 4 * a;
    w_y[1] = (a + 2)*fabs(stemp_y[1] * stemp_y[1] * stemp_y[1]) - (a + 3)*stemp_y[1] * stemp_y[1] + 1;
    w_y[2] = (a + 2)*fabs(stemp_y[2] * stemp_y[2] * stemp_y[2]) - (a + 3)*stemp_y[2] * stemp_y[2] + 1;
    w_y[3] = a*fabs(stemp_y[3] * stemp_y[3] * stemp_y[3]) - 5 * a*stemp_y[3] * stemp_y[3] + 8 * a*fabs(stemp_y[3]) - 4 * a;
}

//trilinear interpolation
int image_rotate(unsigned char* src,unsigned int srcwidth,unsigned int srcheight,
                 unsigned char* dst,unsigned  dstwidth,unsigned int dstheight,
                 int format,int angle)
{
    LOG_CHECK_COND_RETURN((dstwidth%2),-1,"dst data width is odd");
    LOG_CHECK_COND_RETURN((dstheight%2),-1,"dst data height is odd");
    LOG_CHECK_COND_RETURN((srcwidth%2),-1,"src data width is odd");
    LOG_CHECK_COND_RETURN((srcheight%2),-1,"src data height is odd");
    for (unsigned int i = 2; i < dstwidth-4; i++){
        for (unsigned int j = 2; j < dstheight-4; j++){
            //放大后的图像的像素位置相对于源图像的位置
            double x = i*(srcwidth/ dstwidth);
            double y = j*(srcheight / dstheight);
            double w_x[4], w_y[4];//行列方向的加权系数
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
#if 0
//bilinear interpolation
int image_rotate(unsigned char* src,unsigned int srcwidth,unsigned int srcheight,
                 unsigned char* dst,unsigned int dstwidth,unsigned int dstheight,
                 int format,double degree)
{
    double angle = degree  * 3.1415926 / 180.;	//旋转角度
    double co=cos(angle);	//余弦
    double si=sin(angle);	//正弦
    unsigned int rotateW,rotateH;	//旋转后图像的高宽
    unsigned int x,y;
    unsigned int xMin,xMax,yMin,yMax;
    unsigned int xOff,yOff;	//偏移
    double xSrc=0.;
    double ySrc=0.;	//变换后图像的坐标在原图中的坐标
    //计算旋转后的坐标范围
    rotateH=srcwidth*fabs(si)+srcheight*fabs(co);
    rotateW=srcwidth*fabs(co)+srcheight*fabs(si);

    //计算偏移
    xOff=dstwidth/2;
    yOff=dstheight/2;

    yMin=(dstheight-rotateH)/2.;
    yMax=yMin+rotateH+1;	//加1
    xMin=(dstwidth-rotateW)/2.;
    xMax=xMin+rotateW+1;
    for (y=yMin;y<=yMax;y++)
    {
        for (x=xMin;x<=xMax;x++)
        {
            PixValue dst_value={0,0,0,0};
            PixPos p_pos={x,y};
            //求取在原图中的坐标
            ySrc=si*double(x-xOff)+co*double(y-yOff)+double(int(srcheight/2));
            xSrc=co*double(x-xOff)-si*double(y-yOff)+double(int(srcwidth/2));
            //如果在原图范围内
            if (ySrc>=0. && ySrc<srcwidth-0.5 && xSrc>=0. && xSrc<srcwidth-0.5)
            {
                //插值
                unsigned int xSmall=floor(xSrc);
                unsigned int xBig=ceil(xSrc);
                unsigned int ySmall=floor(ySrc);
                unsigned int yBig=ceil(ySrc);

                PixValue temp_value[4];
                if(xSmall>=0 && ySmall>=0)
                {
                    PixPos p_pos={xSmall,ySmall};
                    getPixValueByFormat(src,srcwidth,srcheight,temp_value[0],p_pos,format);
                }
                else {
                    temp_value[0]={0,0,0,0};
                };
                if(xBig<srcwidth && ySmall>=0)
                {
                    PixPos p_pos={xBig,ySmall};
                    getPixValueByFormat(src,srcwidth,srcheight,temp_value[1],p_pos,format);
                }
                else {
                    temp_value[1]={0,0,0,0};
                };
                if(xSmall>=0 && yBig<srcwidth)
                {
                    PixPos p_pos={xSmall,yBig};
                    getPixValueByFormat(src,srcwidth,srcheight,temp_value[2],p_pos,format);
                }
                else {
                    temp_value[2]={0,0,0,0};
                };
                if(xBig<srcwidth && yBig<srcheight)
                {
                    PixPos p_pos={xBig,yBig};
                    getPixValueByFormat(src,srcwidth,srcheight,temp_value[3],p_pos,format);
                }
                else {
                    temp_value[3]={0,0,0,0};
                };
                double ux=xSrc-xSmall;
                double uy=ySrc-ySmall;
                //双线性插值
                dst_value.x=(1-ux)*(1-uy)*temp_value[0].x+(1-ux)*uy*temp_value[2].x+(1-uy)*ux*temp_value[1].x+ux*uy*temp_value[3].x;
                dst_value.y=(1-ux)*(1-uy)*temp_value[0].y+(1-ux)*uy*temp_value[2].y+(1-uy)*ux*temp_value[1].y+ux*uy*temp_value[3].y;
                dst_value.z=(1-ux)*(1-uy)*temp_value[0].z+(1-ux)*uy*temp_value[2].z+(1-uy)*ux*temp_value[1].z+ux*uy*temp_value[3].z;
                dst_value.a=(1-ux)*(1-uy)*temp_value[0].a+(1-ux)*uy*temp_value[2].a+(1-uy)*ux*temp_value[1].a+ux*uy*temp_value[3].a;

            }
            setPixValueByFormat(dst,dstwidth,dstheight,dst_value,p_pos,format);
        }
    }
    return 0;
}
#endif
