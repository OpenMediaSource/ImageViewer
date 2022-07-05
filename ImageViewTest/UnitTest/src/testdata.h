#ifndef TESTDATA_H
#define TESTDATA_H

#include "testdef.h"

#ifdef SRC_IMAGE_DIR
#define SRC_PATH SRC_IMAGE_DIR
#else
#define SRC_PATH "../"
#endif
#ifdef DST_IMAGE_DIR
#define DST_PATH DST_IMAGE_DIR
#else
#define DST_PATH "../"
#endif


static const TestTransferParamsBufferVec gTransferBuffer = {
    //yuv format
    {
        SRC_PATH+std::string("test_nv12.yuv"),
        640,480,
        IMAGE_FORMAT_NV12
    },
    {
        SRC_PATH+std::string("test_nv21.yuv"),
        640,480,
        IMAGE_FORMAT_NV21
    },
    {
        SRC_PATH+std::string("test_yuv410p.yuv"),
        640,480,
        IMAGE_FORMAT_Y410
    },
    {
        SRC_PATH+std::string("test_yuv420p.yuv"),
        640,480,
        IMAGE_FORMAT_I420
    },
    {
        SRC_PATH+std::string("test_yuyv422.yuv"),
        640,480,
        IMAGE_FORMAT_YUY2
    },
    {
        SRC_PATH+std::string("test_p010le.yuv"),
        640,480,
        IMAGE_FORMAT_P010
    },
    //rgba format
    {
        SRC_PATH+std::string("test_rgba.rgb"),
        640,480,
        IMAGE_FORMAT_RGBA
    },
    {
        SRC_PATH+std::string("test_rgb565le.rgb"),
        640,480,
        IMAGE_FORMAT_RGB565
    }
};

#endif // TESTDATA_H
