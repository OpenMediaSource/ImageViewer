#ifndef IMAGE_TRANSFER_H
#define IMAGE_TRANSFER_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <memory.h>
#include<algorithm>
#include "imagestruct.h"
#include "imageutils.h"


/***************rgb to others data format************************/

int rgb_to_yuv(unsigned char* rgb,int rgb_format,unsigned char* yuv,int yuv_format,unsigned int width,unsigned int height);
int rgb_to_rgb(unsigned char* src,int rgb_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);
int rgb_to_raw(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

/***************rgb to others data format************************/

/***************yuv to others data format************************/

/***********************YUV******************************/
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


     * @brief YUV转RGB(查表法)
     *
     * @param yuv  YUV格式缓冲区
     * @param rgb  RGB格式缓冲区
     * @param width      图像宽
     * @param height     图像高
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return 0: OK others: failed
     *
     */
/***********************YUV******************************/

/***********************AYUV******************************/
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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return 0: OK others: failed
     *
     */

/***********************AYUV******************************/

/***********************YV24******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return 0: OK others: failed
     *
     */

/***********************YV24******************************/

/***********************YV32******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return 0: OK others: failed
     *
     */

/***********************YV32******************************/

/***********************Y410******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return 0: OK others: failed
     *
     */

/***********************Y410******************************/

/***********************Y416******************************/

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
     * @param rgb_format[IN]   RGB的格式
     *
     * @return 0: OK others: failed
     *
     */
/***********************Y416******************************/


/***************YUV422 data format************************/

/***********************YUYV******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */

/***********************YUYV******************************/

/***********************YV16******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return no
     *
     */

/***********************YV16******************************/

/***********************P208******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */

/***********************P208******************************/

/***********************VYUY******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */

/***********************VYUY******************************/

/***********************Y210******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */

/***********************Y210******************************/

/***********************Y216******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */
/***********************Y216******************************/

/***********************P010******************************/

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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */

/***********************P010******************************/

/***********************P016******************************/

/**
    * note：
    *       每个Y、U、V均占用2个字节
    *       P016格式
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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */
/***********************P016******************************/

/***************YUV420 data foramt************************/

/***********************I420******************************/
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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */
/***********************I420******************************/
/***********************NV12******************************/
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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */
/***********************NV12******************************/
/***********************NV21******************************/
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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */
/***********************NV21******************************/

/***********************YV12******************************/
/**
    * note：
    *       每个Y、U、V均占用1个字节
    *       YV12格式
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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */
/***********************YV12******************************/
/***********************I010******************************/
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
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */
/***********************I010******************************/

/***************YUV411 data format************************/

/***********************NV11******************************/
/**
    * note：
    *       每个Y、U、V、R、G、B均占用1个字节
    *       NV11格式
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
            第三个像素：Y2 U0 V0
            第四个像素：Y3 U0 V0
     * @brief  NV11转换为RGB24(查表法)
     *
     * @param  nv11[IN]    YUV平面格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */
/***********************NV11******************************/

/***************YUV440 data format************************/

/***********************422V******************************/
/**
    * note：
    *       每个Y、U、V均占用1个字节
    *       422V格式
    *       Y、U、V分开存储，Y占w*h，U、V分别占w*h/2。每行Y有w个，U、V各w/2个。
    *       四个Y共用两个U和V，四个像素有Y分量4个，U、V分量各两个，共8字节，因此一个像素占2字节。

            内存分布如下：
                    w
            +--------------------+
            |Y0Y1Y2Y3...         |
            |YwYw+1...           |   h
            |...                 |
            |                    |
            +--------------------+
            +-----------+
            |U0U1U2.....|
            |...        |
            |...        |   h
            |...        |
            +-----------+
            +-----------+
            |V0V1V2.....|
            |...        |
            |...        |   h
            |...        |
            +-----------+
                w/2

            第一个像素：Y0 U0 V0
            第二个像素：Y1 U1 V1
            第W+1个像素：Yw U0 V0
            第W+2个像素：Yw+1 U1 V1
     * @brief  NV11转换为RGB24(查表法)
     *
     * @param  nv11[IN]    YUV平面格式缓冲区
     * @param  rgb[OUT]   RGB缓冲区
     * @param  width[IN]        图像宽
     * @param  height[IN]       图像高
     * @param  rgb_format[IN]   RGB的格式
     *
     * @return int
     *
     */
/***********************NV11******************************/
//read GRAY data
int y16_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);
int Y8_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);
int Y800_to_rgb24(unsigned char *nv21, unsigned char *rgb, int width, int height);


//the realization function
int yuv_to_rgb(unsigned char* yuv,int yuv_foramt,unsigned char* rgb,int rgb_foramt,unsigned int width,unsigned int height);
int yuv_to_yuv(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

/**************************************YUV内部格式转换****************************************/
int p208_to_yv16(unsigned char* P208, unsigned char* yv16, int width, int height);
int nv12_to_i420(unsigned char* nv12, unsigned char*i420p, int width, int height);
int nv21_to_i420(const unsigned char* nv21, unsigned char* i420p,int image_width, int image_height);
int yuyv_to_i420(const unsigned char *yuyv, unsigned char *i420, unsigned int width, unsigned int height);

/***************yuv to others data format************************/



/***************raw to others data format************************/


int raw_to_rgb(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);
int raw_to_raw(unsigned char* src,int src_format,unsigned char* dst,int dst_format,unsigned int width,unsigned int height);

/***************raw to others data format************************/
#endif // RGB2YUV_H
