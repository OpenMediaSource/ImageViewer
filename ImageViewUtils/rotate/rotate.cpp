#ifdef __linux__
#include <sys/time.h>
#include <unistd.h>
#else
#include <io.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string>
#include <vector>
#include "xgetopt.h"
#include "image.h"
#include "imageformat.h"
#include "inireader.h"
#include "glheadless.h"
#include "formatconv.h"

using namespace std;

typedef struct _MainContext
{
    string src_file;
    string dst_file;
    int width;
    int height;
    int format;
    int dst_width;
    int dst_height;
    int angle;
    string config_file;
    bool hw;
} MainContext;

static int print_help(void)
{
    std::vector<int> formatVec = NsFormat::querySupportFormats();
    printf("ImageViewUtils rotate <options>\n");
    printf("   --in,-i    input file name (raw image)\n");
    printf("   --out,-o   output file name\n");
    printf("   --size,-s  image size, <width>x<height>\n");
    printf("   --if       input format (e.g. NV12, RGB24, RGBA)\n");
    printf("   --angle,-a rotate angle in degrees (e.g. 0/90/180/270 or arbitrary)\n");
    printf("   --hw       use GPU (OpenGL) for format conversion\n");
    printf("   --cfg      input config file\n");
    printf("   --help,-h  show this help\n");
    printf("\n<examples>\n");
    printf("  rotate -i input.rgba -s 1920x1080 --if RGBA --angle 90 -o output.rgba\n");
    printf("  config file : rotate --cfg rotate.ini\n");
    printf("\n<supported formats>\n");
    for (size_t i = 0; i < formatVec.size(); i++)
    {
#define ITERM_COUNT_LINE 8
        if (i % ITERM_COUNT_LINE == 0)
            printf("\t\t");
        printf(" %12s ", NsFormat::mapFormatToString(formatVec[i]).c_str());
        if (i % ITERM_COUNT_LINE == (ITERM_COUNT_LINE - 1))
            printf("\n");
    }
    printf("\n");
    return 0;
}

static MainContext* processCmdline(int argc, char* argv[])
{
    static MainContext mainCtx = {};
    int c;
    const struct xoption long_opts[] = {
        {"help",  xno_argument,       NULL, 'h'},
        {"in",    xrequired_argument, NULL, 'i'},
        {"out",   xrequired_argument, NULL, 'o'},
        {"size",  xrequired_argument, NULL, 's'},
        {"if",    xrequired_argument, NULL, 1},
        {"angle", xrequired_argument, NULL, 'a'},
        {"hw",    xno_argument,       NULL, 3},
        {"cfg",   xrequired_argument, NULL, 2},
        {NULL, xno_argument, NULL, 0}
    };
    int long_index;

    while ((c = xgetopt_long(argc, argv, "i:o:s:a:h?", long_opts, &long_index)) != EOF)
    {
        switch (c)
        {
        case 'i':
            mainCtx.src_file = xoptarg;
            break;
        case 'o':
            mainCtx.dst_file = xoptarg;
            break;
        case 's':
            sscanf(xoptarg, "%dx%d", &mainCtx.width, &mainCtx.height);
            break;
        case 1: // --if
            mainCtx.format = NsFormat::mapStringToFormat(std::string(xoptarg));
            break;
        case 'a':
            mainCtx.angle = atoi(xoptarg);
            break;
        case 3: // --hw
            mainCtx.hw = true;
            break;
        case 2: // --cfg
        {
            string configfile = xoptarg;
            if (access(configfile.c_str(), 0))
                break;
            char keyvalue[256] = {};

            getToken(configfile, "ROTATE", "width", keyvalue);
            mainCtx.width = atoi(keyvalue);
            getToken(configfile, "ROTATE", "height", keyvalue);
            mainCtx.height = atoi(keyvalue);
            getToken(configfile, "ROTATE", "format", keyvalue);
            mainCtx.format = NsFormat::mapStringToFormat(std::string(keyvalue));
            getToken(configfile, "ROTATE", "angle", keyvalue);
            mainCtx.angle = atoi(keyvalue);
            getToken(configfile, "ROTATE", "infile", keyvalue);
            mainCtx.src_file = std::string(keyvalue);
            getToken(configfile, "ROTATE", "outfile", keyvalue);
            mainCtx.dst_file = std::string(keyvalue);
        }
        break;
        case 'h':
        case '?':
            print_help();
            exit(0);
        }
    }
    return &mainCtx;
}

int main(int argc, char** argv)
{
    MainContext* ctx = processCmdline(argc, argv);

    if (ctx->src_file.empty() || ctx->dst_file.empty() ||
        ctx->width <= 0 || ctx->height <= 0)
    {
        printf("missing required arguments\n");
        print_help();
        return -1;
    }

    int normalized = ctx->angle % 360;
    if (normalized < 0) normalized += 360;
    if (normalized == 90 || normalized == 270)
    {
        ctx->dst_width = ctx->height;
        ctx->dst_height = ctx->width;
    }
    else
    {
        ctx->dst_width = ctx->width;
        ctx->dst_height = ctx->height;
    }

    int format = ctx->format;
    unsigned int srcSize = NsFormat::caculateImageSize(ctx->width, ctx->height, format);
    unsigned int dstSize = NsFormat::caculateImageSize(ctx->dst_width, ctx->dst_height, format);
    unsigned char* srcImage = (unsigned char*)malloc(srcSize);
    unsigned char* dstImage = (unsigned char*)malloc(dstSize);

    NsImage::ImRead(ctx->src_file, ctx->width, ctx->height, format, srcImage);

    int ret = 0;
    if (ctx->hw)
    {
        // GPU path: convert source → RGBA, rotate RGBA, convert back
        if (glInitHeadless() == 0 && glMakeHeadlessCurrent())
        {
            GLFormatConverter gpuConverter;
            size_t rgbaSrcSize = static_cast<size_t>(ctx->width) * ctx->height * 4;
            size_t rgbaDstSize = static_cast<size_t>(ctx->dst_width) * ctx->dst_height * 4;
            unsigned char* rgbaSrc = (unsigned char*)malloc(rgbaSrcSize);
            unsigned char* rgbaDst = (unsigned char*)malloc(rgbaDstSize);

            if (rgbaSrc && rgbaDst &&
                gpuConverter.convert(srcImage, format, ctx->width, ctx->height, rgbaSrc))
            {
                ret = NsImage::ImRotate(ctx->width, ctx->height, rgbaSrc,
                    ctx->dst_width, ctx->dst_height, NsFormat::IMAGE_FORMAT_RGBA,
                    ctx->angle, rgbaDst);
                if (ret == 0)
                {
                    ret = NsImage::ImConvert(ctx->dst_width, ctx->dst_height,
                        NsFormat::IMAGE_FORMAT_RGBA, rgbaDst, format, dstImage);
                }
            }
            else
            {
                printf("GPU conversion failed, fallback to CPU\n");
                ret = NsImage::ImRotate(ctx->width, ctx->height, srcImage,
                    ctx->dst_width, ctx->dst_height, format, ctx->angle, dstImage);
            }
            free(rgbaSrc);
            free(rgbaDst);
            glMakeHeadlessNotCurrent();
        }
        else
        {
            printf("GPU init failed, fallback to CPU\n");
            ret = NsImage::ImRotate(ctx->width, ctx->height, srcImage,
                ctx->dst_width, ctx->dst_height, format, ctx->angle, dstImage);
        }
        glShutdownHeadless();
    }
    else
    {
        ret = NsImage::ImRotate(ctx->width, ctx->height, srcImage,
            ctx->dst_width, ctx->dst_height, format, ctx->angle, dstImage);
    }
    if (ret != 0)
    {
        printf("ImRotate failed: %d\n", ret);
        free(srcImage);
        free(dstImage);
        return ret;
    }

    NsImage::ImWrite(ctx->dst_file.c_str(), ctx->dst_width, ctx->dst_height, format, dstImage);

    printf("rotate %dx%d -> %dx%d (%s) angle=%d ok: %s -> %s\n",
        ctx->width, ctx->height,
        ctx->dst_width, ctx->dst_height,
        NsFormat::mapFormatToString(format).c_str(),
        ctx->angle,
        ctx->src_file.c_str(), ctx->dst_file.c_str());

    free(srcImage);
    free(dstImage);
    return 0;
}
