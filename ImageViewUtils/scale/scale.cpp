#ifdef __linux__
#include <sys/time.h>
#include <unistd.h>
#else
#include <io.h>
#endif
#include <stdio.h>
#include <stdlib.h>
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
    string config_file;
    bool hw;
} MainContext;

static int print_help(void)
{
    std::vector<int> formatVec = NsFormat::querySupportFormats();
    printf("ImageViewUtils scale <options>\n");
    printf("   --in,-i    input file name (raw image)\n");
    printf("   --out,-o   output file name\n");
    printf("   --size,-s  input size, <width>x<height>\n");
    printf("   --if       input format (e.g. NV12, RGB24, RGBA)\n");
    printf("   --os       output size, <width>x<height>\n");
    printf("   --hw       use GPU (OpenGL) for format conversion\n");
    printf("   --cfg      input config file\n");
    printf("   --help,-h  show this help\n");
    printf("\n<examples>\n");
    printf("  scale -i input.rgba -s 1920x1080 --if RGBA --os 3840x2160 -o output.rgba\n");
    printf("  config file : scale --cfg scale.ini\n");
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
        {"help", xno_argument,       NULL, 'h'},
        {"in",   xrequired_argument, NULL, 'i'},
        {"out",  xrequired_argument, NULL, 'o'},
        {"size", xrequired_argument, NULL, 's'},
        {"if",   xrequired_argument, NULL, 1},
        {"os",   xrequired_argument, NULL, 2},
        {"hw",   xno_argument,       NULL, 4},
        {"cfg",  xrequired_argument, NULL, 3},
        {NULL, xno_argument, NULL, 0}
    };
    int long_index;

    while ((c = xgetopt_long(argc, argv, "i:o:s:h?", long_opts, &long_index)) != EOF)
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
        case 2: // --os
            sscanf(xoptarg, "%dx%d", &mainCtx.dst_width, &mainCtx.dst_height);
            break;
        case 4: // --hw
            mainCtx.hw = true;
            break;
        case 3: // --cfg
        {
            string configfile = xoptarg;
            if (access(configfile.c_str(), 0))
                break;
            char keyvalue[256] = {};

            getToken(configfile, "SCALE", "width", keyvalue);
            mainCtx.width = atoi(keyvalue);
            getToken(configfile, "SCALE", "height", keyvalue);
            mainCtx.height = atoi(keyvalue);
            getToken(configfile, "SCALE", "dstWidth", keyvalue);
            mainCtx.dst_width = atoi(keyvalue);
            getToken(configfile, "SCALE", "dstHeight", keyvalue);
            mainCtx.dst_height = atoi(keyvalue);
            getToken(configfile, "SCALE", "format", keyvalue);
            mainCtx.format = NsFormat::mapStringToFormat(std::string(keyvalue));
            getToken(configfile, "SCALE", "infile", keyvalue);
            mainCtx.src_file = std::string(keyvalue);
            getToken(configfile, "SCALE", "outfile", keyvalue);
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
        ctx->width <= 0 || ctx->height <= 0 ||
        ctx->dst_width <= 0 || ctx->dst_height <= 0)
    {
        printf("missing required arguments\n");
        print_help();
        return -1;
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
        // GPU path: convert source → RGBA, scale RGBA, convert back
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
                ret = NsImage::ImScale(ctx->width, ctx->height, rgbaSrc,
                    ctx->dst_width, ctx->dst_height, NsFormat::IMAGE_FORMAT_RGBA, rgbaDst);
                if (ret == 0)
                {
                    ret = NsImage::ImConvert(ctx->dst_width, ctx->dst_height,
                        NsFormat::IMAGE_FORMAT_RGBA, rgbaDst, format, dstImage);
                }
            }
            else
            {
                printf("GPU conversion failed, fallback to CPU\n");
                ret = NsImage::ImScale(ctx->width, ctx->height, srcImage,
                    ctx->dst_width, ctx->dst_height, format, dstImage);
            }
            free(rgbaSrc);
            free(rgbaDst);
            glMakeHeadlessNotCurrent();
        }
        else
        {
            printf("GPU init failed, fallback to CPU\n");
            ret = NsImage::ImScale(ctx->width, ctx->height, srcImage,
                ctx->dst_width, ctx->dst_height, format, dstImage);
        }
        glShutdownHeadless();
    }
    else
    {
        ret = NsImage::ImScale(ctx->width, ctx->height, srcImage,
            ctx->dst_width, ctx->dst_height, format, dstImage);
    }
    if (ret != 0)
    {
        printf("ImScale failed: %d\n", ret);
        free(srcImage);
        free(dstImage);
        return ret;
    }

    NsImage::ImWrite(ctx->dst_file.c_str(), ctx->dst_width, ctx->dst_height, format, dstImage);

    printf("scale %dx%d -> %dx%d (%s) ok: %s -> %s\n",
        ctx->width, ctx->height,
        ctx->dst_width, ctx->dst_height,
        NsFormat::mapFormatToString(format).c_str(),
        ctx->src_file.c_str(), ctx->dst_file.c_str());

    free(srcImage);
    free(dstImage);
    return 0;
}
