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

using namespace std;

typedef struct _MainContext
{
    string src_file;
    int src_width;
    int src_height;
    int src_format;
    string dst_file;
    int dst_width;
    int dst_height;
    int dst_format;
    string config_file;
} MainContext;

static int print_help(void)
{
    std::vector<int> formatVec = NsFormat::querySupportFormats();
    printf("ImageViewUtils scale <options>\n");
    printf("   --in,-i input file name (raw image)\n");
    printf("   --cfg input config name (ini, [SCALE])\n");
    printf("   --is input setting info,<width>x<height>@<format>\n");
    printf("   --out,-o output file name\n");
    printf("   --os output setting info,<width>x<height>@<format>\n");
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
        {"os", xrequired_argument, NULL, 3},
        {"out", xrequired_argument, NULL, 4},
        {"cfg", xrequired_argument, NULL, 5},
        {NULL, xno_argument, NULL, 0} };
    int long_index;

    while ((c = xgetopt_long(argc, argv, "i:o:?", long_opts,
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
            mainCtx.src_format = NsFormat::mapStringToFormat(std::string(format));
        }
        break;
        case 3:
        {
            char format[256] = {};
            sscanf(xoptarg, "%dx%d@%s", &mainCtx.dst_width,
                &mainCtx.dst_height, format);
            mainCtx.dst_format = NsFormat::mapStringToFormat(std::string(format));
        }
        break;
        case 4:
        case 'o':
            mainCtx.dst_file = xoptarg;
            break;
        case 5:
        {
            string configfile = xoptarg;
            if (!access(configfile.c_str(), 0))
                break;
            char keyvalue[256] = {};
            getToken(configfile, "SCALE", "srcWidth", keyvalue);
            mainCtx.src_width = atoi(keyvalue);
            getToken(configfile, "SCALE", "srcHeight", keyvalue);
            mainCtx.src_height = atoi(keyvalue);
            getToken(configfile, "SCALE", "dstWidth", keyvalue);
            mainCtx.dst_width = atoi(keyvalue);
            getToken(configfile, "SCALE", "dstHeight", keyvalue);
            mainCtx.dst_height = atoi(keyvalue);
            getToken(configfile, "SCALE", "format", keyvalue);
            mainCtx.src_format = NsFormat::mapStringToFormat(std::string(keyvalue));
            mainCtx.dst_format = mainCtx.src_format;
            getToken(configfile, "SCALE", "infile", keyvalue);
            mainCtx.src_file = std::string(keyvalue);
            getToken(configfile, "SCALE", "outfile", keyvalue);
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
        ctx->src_width <= 0 || ctx->src_height <= 0 ||
        ctx->dst_width <= 0 || ctx->dst_height <= 0)
    {
        printf("missing required arguments\n");
        print_help();
        return -1;
    }

    if (ctx->src_format != ctx->dst_format)
    {
        printf("scale requires the same format for src/dst (got %s -> %s)\n",
            NsFormat::mapFormatToString(ctx->src_format).c_str(),
            NsFormat::mapFormatToString(ctx->dst_format).c_str());
        return -1;
    }

    int format = ctx->src_format;
    unsigned int srcSize = NsFormat::caculateImageSize(ctx->src_width, ctx->src_height, format);
    unsigned int dstSize = NsFormat::caculateImageSize(ctx->dst_width, ctx->dst_height, format);
    unsigned char* srcImage = (unsigned char*)malloc(srcSize);
    unsigned char* dstImage = (unsigned char*)malloc(dstSize);

    NsImage::ImRead(ctx->src_file, ctx->src_width, ctx->src_height, format, srcImage);

    int ret = NsImage::ImScale(ctx->src_width, ctx->src_height, srcImage,
        ctx->dst_width, ctx->dst_height, format, dstImage);
    if (ret != 0)
    {
        printf("ImScale failed: %d\n", ret);
        free(srcImage);
        free(dstImage);
        return ret;
    }

    NsImage::ImWrite(ctx->dst_file.c_str(), ctx->dst_width, ctx->dst_height, format, dstImage);

    printf("scale %dx%d -> %dx%d (%s) ok: %s -> %s\n",
        ctx->src_width, ctx->src_height,
        ctx->dst_width, ctx->dst_height,
        NsFormat::mapFormatToString(format).c_str(),
        ctx->src_file.c_str(), ctx->dst_file.c_str());

    free(srcImage);
    free(dstImage);
    return 0;
}
