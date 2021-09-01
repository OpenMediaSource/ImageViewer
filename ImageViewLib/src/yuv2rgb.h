#ifndef YUV2RGB_H
#define YUV2RGB_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>

using namespace std;


#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

/**
 * @file   yuv2rgb.h
 *
 */

//YUV444 data to rgb24
/**
 * note：
            每个Y、U、V、R、G、B均占用1个字节
            YUV格式
            Y、U、V混合存储，Y占w*h，U、V分别占w*h，w*h。每行Y有w个，U、V都是各w个。
            两个Y共用一个U和V，两个像素有Y分量2个，U、V分量都是2个，共6字节，因此一个像素占3字节。

            内存分布如下：
                             3*w
            +------------------------------------+
            |Y0U0V0Y1U1V1Y2U2V2Y3U3V3...         |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第三个像素：Y2 U1 V1
            第四个像素：Y3 U1 V1


     * @brief YUV转RGB24(查表法)
     *
     * @param yuv  YUV格式缓冲区
     * @param rgb  RGB24格式缓冲区
     * @param width      图像宽
     * @param height     图像高
     *
     * @return 0: OK -1: failed
     *
     */
int yuv_to_rgb24(unsigned char* yuv,unsigned char* rgb, int width, int height);
int ayuv_to_rgb24(unsigned char *ayuv, unsigned char *rgb, int width, int height);
int yv24_to_rgb24(unsigned char *yv24, unsigned char *rgb, int width, int height);
int yv32_to_rgb24(unsigned char *yv32, unsigned char *rgb, int width, int height);
int y410_to_rgb24(unsigned char *y410, unsigned char *rgb, int width, int height);
int y416_to_rgb24(unsigned char *y416, unsigned char *rgb, int width, int height);


//YUV422 data to rgb24
/**
    * note：
    *       每个Y、U、V、R、G、B均占用1个字节
    *       YUYV(YUV422)格式
    *       Y、U、V混合存储，Y占w*h，U、V分别占w*h，w*h。每行Y有w个，U、V各w/2个。
    *       两个Y共用一个U和V，两个像素有Y分量2个，U、V分量各一个，共4字节，因此一个像素占2字节。

            内存分布如下：
                             2*w
            +----------------------------+
            |Y0U0Y1V1Y2U2Y3V3...         |
            |...                         |   h
            |...                         |
            |                            |
            +----------------------------+
            第一个像素：Y0 U0 V1
            第二个像素：Y1 U0 V1
            第三个像素：Y2 U2 V3
            第四个像素：Y3 U2 V3
     * @brief  YUYV转换为RGB24(查表法)
     *
     * @param  yuyv[IN]    YV16平面格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */

int yuyv_to_rgb(unsigned char *yuyv,unsigned char *rgb,int iWidth,int iHeight);

/**
    * note：
    *       每个Y、U、V、R、G、B均占用1个字节
    *       YV16格式
    *       Y、U、V分开存储，Y占w*h，U、V分别都占w*h/2。每行Y有w个，U、V都是w/2个。
    *       两个Y共用一个U和V，两个像素有Y分量2个，U、V分量各一个，共4字节，因此一个像素占2字节。

            内存分布如下：
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |...                 |   h
            |...                 |
            |                    |
            +--------------------+
            |U0U1      |
            |...       |   h
            |...       |
            |          |
            +----------+
            |V0V1      |
            |...       |  h
            |...       |
            |          |
            +----------+
                w/2

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第三个像素：Y2 U1 V1
            第四个像素：Y3 U1 V1
     * @brief  YV16转换为RGB24(查表法)
     *
     * @param  yv16[IN]    YV16平面格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return no
     *
     */
int yv16_to_rgb24(unsigned char* yv16, unsigned char* rgb, int width, int height);

/**
    * note：
    *       每个Y、U、V、R、G、B均占用1个字节
    *       P208(YUV422SP)格式
    *       Y、U、V分开存储，Y占w*h，U、V分别占w*h/2。每行Y有w个，U、V各w/2个。
    *       两个Y共用一个U和V，两个像素有Y分量2个，U、V分量各一个，共4字节，因此一个像素占2字节。

            内存分布如下：
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |...                 |   h
            |...                 |
            |                    |
            +--------------------+
            |U0V0U1V1...         |
            |...                 |   h
            |...                 |
            |                    |
            +--------------------+

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第三个像素：Y2 U1 V1
            第四个像素：Y3 U1 V1
     * @brief  P208转换为RGB24(查表法)
     *
     * @param  p208[IN]    YV16平面格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */
int p208_to_rgb24(unsigned char* p208, unsigned char* rgb, int width, int height);
int yuy2_to_rgb24(unsigned char *yuy2, unsigned char *rgb, int width, int height);
int vyuy_to_rgb24(unsigned char *vyuy, unsigned char *rgb, int width, int height);
int y210_to_rgb24(unsigned char *y210, unsigned char *rgb, int width, int height);
int y216_to_rgb24(unsigned char *y216, unsigned char *rgb, int width, int height);
int p010_to_rgb24(unsigned char *p010, unsigned char *rgb, int width, int height);
int p016_to_rgb24(unsigned char *p016, unsigned char *rgb, int width, int height);

/**
    * note：
    *       每个Y、U、V、R、G、B均占用1个字节
    *       I420(YUV420P)格式
    *       Y、U、V分开存储，Y占w*h，U、V分别占w*h/4。每行Y有w个，U、V各w/4个。
    *       四个Y共用一个U和V，四个像素有Y分量4个，U、V分量各一个，共6字节，因此一个像素占1.5字节。

            内存分布如下：
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |...                 |   h
            |...                 |
            |                    |
            +--------------------+
            |U0U1      |
            |...       |   h/2
            +----------+
            |V0V1      |
            |...       |  h/2
            +----------+
                w/2

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第三个像素：Y2 U0 V0
            第四个像素：Y3 U0 V0
     * @brief  I420转换为RGB24(查表法)
     *
     * @param  i420[IN]    YV16平面格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */
int i420_to_rgb24(unsigned char* i420,unsigned char* rgb, int width,int height);
/**
    * note：
    *       每个Y、U、V、R、G、B均占用1个字节
    *       NV12格式
    *       Y、U、V分开存储，Y占w*h，U、V分别占w*h/4。每行Y有w个，U、V各w/4个。
    *       四个Y共用一个U和V，四个像素有Y分量4个，U、V分量各一个，共6字节，因此一个像素占1.5字节。

            内存分布如下：
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |YwYw+1...           |   h
            |...                 |
            |                    |
            +--------------------+
            |U0V0U1V1...|
            |...        |   h/2
            +-----------+
                w/2

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第三个像素：Yw U0 V0
            第四个像素：Yw+1 U0 V0
     * @brief  NV12转换为RGB24(查表法)
     *
     * @param  nv12[IN]    YV16平面格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */
int nv12_to_rgb24(unsigned char *nv12, unsigned char *rgb, int width, int height);
/**
    * note：
    *       每个Y、U、V、R、G、B均占用1个字节
    *       NV21格式
    *       Y、U、V分开存储，Y占w*h，U、V分别占w*h/4。每两行Y有2*w个，U、V各w/4个。
    *       四个Y共用一个U和V，四个像素有Y分量4个，U、V分量各一个，共6字节，因此一个像素占1.5字节。

            内存分布如下：
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |YwYw+1...           |   h
            |...                 |
            |                    |
            +--------------------+
            |V0U0V1U1...|
            |...        |   h/2
            +-----------+
                w/2

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第三个像素：Yw U0 V0
            第四个像素：Yw+1 U0 V0
     * @brief  NV21转换为RGB24(查表法)
     *
     * @param  nv21[IN]    YV16平面格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */

int nv21_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);
int yv12_to_rgb24(unsigned char *yv12, unsigned char *rgb, int width, int height);
int i010_to_rgb24(unsigned char *i010, unsigned char *rgb, int width, int height);

//read YUV440 data
int nv11_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);


//read GRAY data
int y16_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);
int Y8_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);
int Y800_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);

/**************************************YUV内部格式转换****************************************/
int p208_to_yv16(unsigned char* P208, unsigned char* yv16, int width, int height);
int nv12_to_i420(unsigned char* nv12, unsigned char*i420p, int width, int height);
int nv21_to_i420(const unsigned char* nv21, unsigned char* i420p,int image_width, int image_height);
int yuyv_to_i420(const unsigned char *yuyv, unsigned char *i420, unsigned int width, unsigned int height);

#endif // YUV2RGB_H
