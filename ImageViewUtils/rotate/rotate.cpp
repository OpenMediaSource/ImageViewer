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

using namespace std;

typedef struct _MainContext
{
    string src_file;
    int src_width;
    int src_height;
    int format;
    string dst_file;
    int dst_width;
    int dst_height;
    int angle;
    string config_file;
} MainContext;

static int print_help(void)
{
    std::vector<int> formatVec = NsFormat::querySupportFormats();
    printf("ImageViewUtils rotate <options>\n");
    printf("   --in,-i input file name (raw image)\n");
    printf("   --cfg input config name (ini, [ROTATE])\n");
    printf("   --is input setting info,<width>x<height>@<format>\n");
    printf("   --out,-o output file name\n");
    printf("   --angle,-a rotate angle in degrees (e.g. 0/90/180/270 or arbitrary)\n");
    printf("<options values>\n");
    printf("\tformat :\n");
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
    static MainContext mainCtx;
    int c;
    const struct xoption long_opts[] = {
        {"help", xno_argument, NULL, 0},
        {"in", xrequired_argument, NULL, 1},
        {"is", xrequired_argument, NULL, 2},
        {"out", xrequired_argument, NULL, 3},
        {"angle", xrequired_argument, NULL, 4},
        {"cfg", xrequired_argument, NULL, 5},
        {NULL, xno_argument, NULL, 0} };
    int long_index;

    while ((c = xgetopt_long(argc, argv, "i:o:a:?", long_opts,
        &long_index)) != EOF)
    {
        switch (c)
        {
        case 1:
        case 'i':
            mainCtx.src_file = xoptarg;
            break;
        case 2:
        {
            char format[256] = {};
            sscanf(xoptarg, "%dx%d@%s", &mainCtx.src_width,
                &mainCtx.src_height, format);
            mainCtx.format = NsFormat::mapStringToFormat(std::string(format));
        }
        break;
        case 3:
        case 'o':
            mainCtx.dst_file = xoptarg;
            break;
        case 4:
        case 'a':
            mainCtx.angle = atoi(xoptarg);
            break;
        case 5:
        {
            string configfile = xoptarg;
            if (!access(configfile.c_str(), 0))
                break;
            char keyvalue[256] = {};
            getToken(configfile, "ROTATE", "srcWidth", keyvalue);
            mainCtx.src_width = atoi(keyvalue);
            getToken(configfile, "ROTATE", "srcHeight", keyvalue);
            mainCtx.src_height = atoi(keyvalue);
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
        case 0:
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
        ctx->src_width <= 0 || ctx->src_height <= 0)
    {
        printf("missing required arguments\n");
        print_help();
        return -1;
    }

    int normalized = ctx->angle % 360;
    if (normalized < 0) normalized += 360;
    if (normalized == 90 || normalized == 270)
    {
        ctx->dst_width = ctx->src_height;
        ctx->dst_height = ctx->src_width;
    }
    else
    {
        ctx->dst_width = ctx->src_width;
        ctx->dst_height = ctx->src_height;
    }

    int format = ctx->format;
    unsigned int srcSize = NsFormat::caculateImageSize(ctx->src_width, ctx->src_height, format);
    unsigned int dstSize = NsFormat::caculateImageSize(ctx->dst_width, ctx->dst_height, format);
    unsigned char* srcImage = (unsigned char*)malloc(srcSize);
    unsigned char* dstImage = (unsigned char*)malloc(dstSize);

    NsImage::ImRead(ctx->src_file, ctx->src_width, ctx->src_height, format, srcImage);

    int ret = NsImage::ImRotate(ctx->src_width, ctx->src_height, srcImage,
        ctx->dst_width, ctx->dst_height, format, ctx->angle, dstImage);
    if (ret != 0)
    {
        printf("ImRotate failed: %d\n", ret);
        free(srcImage);
        free(dstImage);
        return ret;
    }

    NsImage::ImWrite(ctx->dst_file.c_str(), ctx->dst_width, ctx->dst_height, format, dstImage);

    printf("rotate %dx%d -> %dx%d (%s) angle=%d ok: %s -> %s\n",
        ctx->src_width, ctx->src_height,
        ctx->dst_width, ctx->dst_height,
        NsFormat::mapFormatToString(format).c_str(),
        ctx->angle,
        ctx->src_file.c_str(), ctx->dst_file.c_str());

    free(srcImage);
    free(dstImage);
    return 0;
}
