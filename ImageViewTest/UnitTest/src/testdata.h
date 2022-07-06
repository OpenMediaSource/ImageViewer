#ifndef TESTDATA_H
#define TESTDATA_H

#include "testdef.h"

#define STR(X) #X

#ifndef SRC_DIR
#define SRC_IMAGE_DIR STR(SRC_DIR)
#else
#define SRC_IMAGE_DIR "../../testImage/"
#endif

#ifndef DST_DIR
#define DST_IMAGE_DIR STR(SRC_DIR)
#else
#define DST_IMAGE_DIR "../../outImage/"
#endif


static const TestTransferParamsBufferVec gSrcTransferBuffer = {
    //yuv format
    {
        SRC_IMAGE_DIR+std::string("test_nv12.yuv"),
        640,480,
        IMAGE_FORMAT_NV12
    },
    {
        SRC_IMAGE_DIR+std::string("test_nv21.yuv"),
        640,480,
        IMAGE_FORMAT_NV21
    },
    {
        SRC_IMAGE_DIR+std::string("test_yuv410p.yuv"),
        640,480,
        IMAGE_FORMAT_Y410
    },
    {
        SRC_IMAGE_DIR+std::string("test_yuv420p.yuv"),
        640,480,
        IMAGE_FORMAT_I420
    },
    {
        SRC_IMAGE_DIR+std::string("test_yuyv422.yuv"),
        640,480,
        IMAGE_FORMAT_YUY2
    },
    {
        SRC_IMAGE_DIR+std::string("test_p010le.yuv"),
        640,480,
        IMAGE_FORMAT_P010
    },
    //rgba format
    {
        SRC_IMAGE_DIR+std::string("test_rgba.rgb"),
        640,480,
        IMAGE_FORMAT_RGBA
    },
    {
        SRC_IMAGE_DIR+std::string("test_rgb565le.rgb"),
        640,480,
        IMAGE_FORMAT_RGB565
    }
};
static const TestTransferParamsBufferVec gDstTransferBuffer = {
    //yuv format
    {
        DST_IMAGE_DIR,
        640,480,
        IMAGE_FORMAT_NV12
    },
    {
        DST_IMAGE_DIR,
        640,480,
        IMAGE_FORMAT_NV21
    },
    {
        DST_IMAGE_DIR,
        640,480,
        IMAGE_FORMAT_Y410
    },
    {
        DST_IMAGE_DIR,
        640,480,
        IMAGE_FORMAT_I420
    },
    {
        DST_IMAGE_DIR,
        640,480,
        IMAGE_FORMAT_YUY2
    },
    {
        DST_IMAGE_DIR,
        640,480,
        IMAGE_FORMAT_P010
    },
    //rgba format
    {
        DST_IMAGE_DIR,
        640,480,
        IMAGE_FORMAT_RGBA
    },
    {
        DST_IMAGE_DIR+std::string("test_rgb565le.rgb"),
        640,480,
        IMAGE_FORMAT_RGB565
    }
};
#endif // TESTDATA_H
