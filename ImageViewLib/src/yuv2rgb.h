#ifndef YUV2RGB_H
#define YUV2RGB_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>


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

/***************YUV444 data to rgb24************************/
/**
 * note：
            每个A、Y、U、V均占用1个字节
            YUV格式
            Y、U、V混合存储，Y,U,V分别都占w*h字节。每行Y,U,V都是各w个。
            每个像素有Y,U,V分量都是1个,共3字节,因此一个像素占3字节。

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
     * @return 0: OK others: failed
     *
     */
int yuv_to_rgb24(unsigned char* yuv,unsigned char* rgb, int width, int height);
/**
 * note：
            每个A、Y、U、V均占用1个字节
            AYUV格式
            A,Y,U,V混合存储，A,Y,U,V分别都占w*h字节。每行A,Y,U,V都是各w个。
            每个像素有A,Y,U,V分量都是1个,共4字节,因此一个像素占4字节。

            内存分布如下：
                             4*w
            +------------------------------------+
            |A0Y0U0V0A1Y1U1V1A2Y2U2V2A3Y3U3V3... |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            第一个像素：A0 Y0 U0 V0
            第二个像素：A1 Y1 U0 V0
            第三个像素：A2 Y2 U1 V1
            第四个像素：A3 Y3 U1 V1


     * @brief AYUV转RGB24(查表法)
     *
     * @param ayuv  YUV格式缓冲区
     * @param rgb  RGB24格式缓冲区
     * @param width      图像宽
     * @param height     图像高
     *
     * @return 0: OK others: failed
     *
     */
int ayuv_to_rgb24(unsigned char *ayuv, unsigned char *rgb, int width, int height);
/**
 * note：
            每个Y、U、V均占用1个字节
            YV24格式
            Y,U,V分别存储，Y,U,V分别都占w*h字节。每行Y,U,V都是各w个。
            每个像素有Y,U,V分量都是1个,共3字节,因此一个像素占3字节。

            内存分布如下：
                             w
            +------------------------------------+
            |Y0Y1Y2Y3...                         |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            +------------------------------------+
            |V0V1V2V3...                         |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            +------------------------------------+
            |U0U1U2U3...                         |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第三个像素：Y2 U1 V1
            第四个像素：Y3 U1 V1


     * @brief YV24转RGB24(查表法)
     *
     * @param yv24  YUV格式缓冲区
     * @param rgb  RGB24格式缓冲区
     * @param width      图像宽
     * @param height     图像高
     *
     * @return 0: OK others: failed
     *
     */
int yv24_to_rgb24(unsigned char *yv24, unsigned char *rgb, int width, int height);
/**
 * note：
            每个A、Y、U、V均占用1个字节
            YV32格式
            A,Y,U,V分别存储,A,Y,U,V分别都占w*h字节。每行A,Y,U,V都是各w个。
            每个像素有A,Y,U,V分量都是1个,共4字节,因此一个像素占4字节。

            内存分布如下：
                             w
            +------------------------------------+
            |A0A1A2A3...                         |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            +------------------------------------+
            |Y0Y1Y2Y3...                         |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            +------------------------------------+
            |V0V1V2V3...                         |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            +------------------------------------+
            |U0U1U2U3...                         |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            第一个像素：A0 Y0 U0 V0
            第二个像素：A1 Y1 U1 V1
            第三个像素：A2 Y2 U2 V2
            第四个像素：A3 Y3 U3 V3


     * @brief YV32转RGB24(查表法)
     *
     * @param yv32  YUV格式缓冲区
     * @param rgb  RGB24格式缓冲区
     * @param width      图像宽
     * @param height     图像高
     *
     * @return 0: OK others: failed
     *
     */
int yv32_to_rgb24(unsigned char *yv32, unsigned char *rgb, int width, int height);
/**
 * note：
            每个A、Y、U、V均占用1个字节
            Y410格式
            A,V,Y,U混合存储,每个像素是四字节小端值，A,V,Y,U分别位于值的[31:30], [29:20], [19:10], [9:0]位上。
            内存分布如下：
                             w*4
            +------------------------------------+
            |A0V0Y0U01A2V2Y2U2A3V3Y3U3...        |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            第一个像素：A0 Y0 U0 V0
            第二个像素：A1 Y1 U1 V1
            第三个像素：A2 Y2 U2 V2
            第四个像素：A3 Y3 U3 V3


     * @brief Y410转RGB24(查表法)
     *
     * @param y410  YUV格式缓冲区
     * @param rgb  RGB24格式缓冲区
     * @param width      图像宽
     * @param height     图像高
     *
     * @return 0: OK others: failed
     *
     */
int y410_to_rgb24(unsigned char *y410, unsigned char *rgb, int width, int height);
/**
 * note：
            每个A、Y、U、V均占用1个字节
            Y416格式
            A,V,Y,U混合存储,A,V,Y,U每个分量占两个字节。
            内存分布如下：
                             w*8
            +------------------------------------+
            |A0V0Y0U01A2V2Y2U2A3V3Y3U3...        |
            |...                                 |   h
            |...                                 |
            |                                    |
            +------------------------------------+
            第一个像素：A0 Y0 U0 V0
            第二个像素：A1 Y1 U1 V1
            第三个像素：A2 Y2 U2 V2
            第四个像素：A3 Y3 U3 V3


     * @brief Y416转RGB24(查表法)
     *
     * @param y416  YUV格式缓冲区
     * @param rgb  RGB24格式缓冲区
     * @param width      图像宽
     * @param height     图像高
     *
     * @return 0: OK others: failed
     *
     */
int y416_to_rgb24(unsigned char *y416, unsigned char *rgb, int width, int height);


/***************YUV422 data to rgb24************************/

/**
    * note：
    *       每个Y、U、V均占用1个字节
    *       YUYV格式
    *       Y、U、V混合存储,Y占w*h,U、V分别占w*h/2。每行Y有w个,U、V各w/2个。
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
     * @param  yuyv[IN]    YUV格式缓冲区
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
    *       每个Y、U、V均占用1个字节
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
            |V0V1      |
            |...       |   h
            |...       |
            |          |
            +----------+
            |U0U1      |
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
     * @param  yv16[IN]    YUV格式缓冲区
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
    *       每个Y、U、V均占用1个字节
    *       P208格式
    *       Y、U和V分开存储，Y占w*h，U、V分别占w*h/2。每行Y有w个，U、V各w/2个。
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
     * @param  p208[IN]    YUV格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */
int p208_to_rgb24(unsigned char* p208, unsigned char* rgb, int width, int height);
/**
    * note：
    *       每个Y、U、V均占用1个字节
    *       VYUY格式
    *       V、Y、U、Y混合存储,Y占w*h,U、V分别占w*h/2。每行Y有w个,U、V各w/2个。
    *       两个Y共用一个U和V，两个像素有Y分量2个，U、V分量各一个，共4字节，因此一个像素占2字节。

            内存分布如下：
                             2*w
            +----------------------------+
            |V0Y0U1Y1V2Y2U3Y3...         |
            |...                         |   h
            |...                         |
            |                            |
            +----------------------------+
            第一个像素：Y0 U1 V0
            第二个像素：Y1 U1 V0
            第三个像素：Y2 U3 V2
            第四个像素：Y3 U3 V2
     * @brief  VYUY转换为RGB24(查表法)
     *
     * @param  vyuy[IN]    YUV格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */

int vyuy_to_rgb24(unsigned char *vyuy, unsigned char *rgb, int width, int height);
/**
    * note：
    *       每个Y、U、V均占用2个字节
    *       Y210格式
    *       Y、U、V混合存储,Y占w*h*2,U、V分别占w*h。每行Y有w个,U、V各w/2个，但每个分量占16位，仅仅高十位有效。
    *       两个Y共用一个U和V，两个像素有Y分量2个，U、V分量各一个，共8字节，因此一个像素占4字节。

            内存分布如下：
                             4*w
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
     * @brief  Y210转换为RGB24(查表法)
     *
     * @param  y210[IN]    YUV格式缓冲区
     * @param  rgb[OUT]    RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */

int y210_to_rgb24(unsigned char *y210, unsigned char *rgb, int width, int height);
/**
    * note：
    *       每个Y、U、V均占用2个字节
    *       Y216格式
    *       Y、U、V混合存储,Y占w*h*2,U、V分别占w*h。每行Y有w个,U、V各w/2个，但每个分量占16位。
    *       两个Y共用一个U和V，两个像素有Y分量2个，U、V分量各一个，共8字节，因此一个像素占4字节。

            内存分布如下：
                             4*w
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
     * @brief  Y216转换为RGB24(查表法)
     *
     * @param  y216[IN]    Y216格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */

int y216_to_rgb24(unsigned char *y216, unsigned char *rgb, int width, int height);
/**
    * note：
    *       每个Y、U、V均占用2个字节
    *       P010格式
    *       Y、U、V分开存储，Y占w*h，U、V分别占w*h/2。每两行Y有w个，U、V各w/2个,但每个分量占16位，仅仅高十位有效。
    *       两个Y共用一个U和V，两个像素有Y分量2个，U、V分量各一个，共8字节，因此一个像素占4字节。

            内存分布如下：
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |YwYw+1...           |   h
            |...                 |
            |                    |
            +--------------------+
            |U0V0U1V1         ...|
            |...                 |   h/2
            +--------------------+

            第一个像素：Y0 U0 V1
            第二个像素：Y1 U0 V1
            第三个像素：Y2 U2 V3
            第四个像素：Y3 U2 V3

     * @brief  P010转换为RGB24(查表法)
     *
     * @param  p010[IN]    YUV格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */
int p010_to_rgb24(unsigned char *p010, unsigned char *rgb, int width, int height);
/**
    * note：
    *       每个Y、U、V均占用2个字节
    *       P010格式
    *       Y、U、V分开存储，Y占w*h，U、V分别占w*h/2。每两行Y有w个，U、V各w/2个,但每个分量占16位。
    *       两个Y共用一个U和V，两个像素有Y分量2个，U、V分量各一个，共8字节，因此一个像素占4字节。

            内存分布如下：
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |YwYw+1...           |   h
            |...                 |
            |                    |
            +--------------------+
            |U0V0U1V1         ...|
            |...                 |   h/2
            +--------------------+

            第一个像素：Y0 U0 V1
            第二个像素：Y1 U0 V1
            第三个像素：Y2 U2 V3
            第四个像素：Y3 U2 V3

     * @brief  P010转换为RGB24(查表法)
     *
     * @param  p010[IN]    YUV格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */
int p016_to_rgb24(unsigned char *p016, unsigned char *rgb, int width, int height);


/***************YUV420 data to rgb24************************/
/**
    * note：
    *       每个Y、U、V、R、G、B均占用1个字节
    *       I420格式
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
            +----------+
            |U0U1      |
            |...       |   h/2
            +----------+
            +----------+
            |V0V1      |
            |...       |  h/2
            +----------+
                w/2

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第w+1个像素：Yw U0 V0
            第w+2个像素：Yw+1 U0 V0
     * @brief  I420转换为RGB24(查表法)
     *
     * @param  i420[IN]    YUV格式缓冲区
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
            +-----------+
            |U0V0U1V1...|
            |...        |   h/2
            +-----------+
                w/2

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第w+1个像素：Yw U0 V0
            第w+2个像素：Yw+1 U0 V0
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
     * @param  nv21[IN]    YUV格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */

int nv21_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);
/**
    * note：
    *       每个Y、U、V均占用1个字节
    *       I420格式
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
            +----------+
            |V0V1      |
            |...       |   h/2
            +----------+
            +----------+
            |U0U1      |
            |...       |  h/2
            +----------+
                w/2

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第w+1个像素：Yw U0 V0
            第w+2个像素：Yw+1 U0 V0
     * @brief  YV12转换为RGB24(查表法)
     *
     * @param  i420[IN]    YUV格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */
int yv12_to_rgb24(unsigned char *yv12, unsigned char *rgb, int width, int height);
/**
    * note：
    *       每个Y、U、V均占用1个字节
    *       I010格式
    *       Y、U、V分开存储，Y占w*h，U、V分别占w*h/4。每行Y有w个，U、V各w/4个,但每个分量占16位，仅仅高十位有效。
    *       四个Y共用一个U和V，四个像素有Y分量4个，U、V分量各一个，共12字节，因此一个像素占3字节。

            内存分布如下：
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |YwYw+1...           |   h
            |...                 |
            |                    |
            +--------------------+
            +----------+
            |V0V1      |
            |...       |   h/2
            +----------+
            +----------+
            |U0U1      |
            |...       |  h/2
            +----------+
                w/2

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U0 V0
            第w+1个像素：Yw U0 V0
            第w+2个像素：Yw+1 U0 V0
     * @brief  I010转换为RGB24(查表法)
     *
     * @param  i010[IN]    YUV格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     *
     * @return int
     *
     */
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
