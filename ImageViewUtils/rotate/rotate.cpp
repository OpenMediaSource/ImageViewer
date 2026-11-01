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
#include "imagecolormatrix.h"
#include "inireader.h"
#include "glheadless.h"
#include "glformattrans.h"
#include "perfstat.h"

using namespace std;

struct MainContext
{
    string srcFile;
    string dstFile;
    int width;
    int height;
    int format;
    int dstWidth;
    int dstHeight;
    int angle;
    string configFile;
    bool hw;
    bool perf;
    string perfTrace;
};

static void SetColorMatrixEnv(const char* value)
{
#ifdef __linux__
    setenv(IMAGE_YUV_MATRIX_ENV, value, 1);
#else
    _putenv_s(IMAGE_YUV_MATRIX_ENV, value);
#endif
}

static int PrintHelp(void)
{
    std::vector<int> formatVec = Format::QuerySupportFormats();
    printf("ImageViewUtils rotate <options>\n");
    printf("   --in,-i    input file name (raw image)\n");
    printf("   --out,-o   output file name\n");
    printf("   --size,-s  image size, <width>x<height>\n");
    printf("   --if       input format (e.g. NV12, RGB24, RGBA)\n");
    printf("   --angle,-a rotate angle in degrees (e.g. 0/90/180/270 or arbitrary)\n");
    printf("   --matrix   YUV<->RGB color matrix: bt601 (default), bt709, bt2020\n");
    printf("   --hw       use GPU (OpenGL) for format conversion\n");
    printf("   --cfg      input config file\n");
    printf("   --perf     print timing statistics when finished\n");
    printf("   --perf-trace <file> record a Perfetto/Chrome JSON trace\n");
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
        printf(" %12s ", Format::MapFormatToString(formatVec[i]).c_str());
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
    const struct xoption longOpts[] = {
        {"help",  xno_argument,       NULL, 'h'},
        {"in",    xrequired_argument, NULL, 'i'},
        {"out",   xrequired_argument, NULL, 'o'},
        {"size",  xrequired_argument, NULL, 's'},
        {"if",    xrequired_argument, NULL, 1},
        {"angle", xrequired_argument, NULL, 'a'},
        {"hw",    xno_argument,       NULL, 3},
        {"cfg",   xrequired_argument, NULL, 2},
        {"perf", xno_argument,        NULL, 4},
        {"perf-trace", xrequired_argument, NULL, 5},
        {"matrix", xrequired_argument, NULL, 6},
        {NULL, xno_argument, NULL, 0}
    };
    int longIndex;

    while ((c = xgetopt_long(argc, argv, "i:o:s:a:h?", longOpts, &longIndex)) != EOF)
    {
        switch (c)
        {
        case 'i':
            mainCtx.srcFile = xoptarg;
            break;
        case 'o':
            mainCtx.dstFile = xoptarg;
            break;
        case 's':
            sscanf(xoptarg, "%dx%d", &mainCtx.width, &mainCtx.height);
            break;
        case 1: // --if
            mainCtx.format = Format::MapStringToFormat(std::string(xoptarg));
            break;
        case 'a':
            mainCtx.angle = atoi(xoptarg);
            break;
        case 3: // --hw
            mainCtx.hw = true;
            break;
        case 4: // --perf
            mainCtx.perf = true;
            break;
        case 5: // --perf-trace
            mainCtx.perfTrace = xoptarg;
            break;
        case 6: // --matrix
        {
            if (ParseYuvColorMatrix(xoptarg) < 0)
            {
                printf("invalid --matrix value '%s' (expected bt601, bt709 or bt2020)\n",
                       xoptarg);
                PrintHelp();
                exit(1);
            }
            // highest priority: run-scoped environment override, read by
            // GetYuvColorMatrix() before the first conversion
            SetColorMatrixEnv(xoptarg);
            break;
        }
        case 2: // --cfg
        {
            string configfile = xoptarg;
            if (access(configfile.c_str(), 0))
                break;
            char keyvalue[256] = {};

            GetToken(configfile, "ROTATE", "width", keyvalue);
            mainCtx.width = atoi(keyvalue);
            GetToken(configfile, "ROTATE", "height", keyvalue);
            mainCtx.height = atoi(keyvalue);
            GetToken(configfile, "ROTATE", "format", keyvalue);
            mainCtx.format = Format::MapStringToFormat(std::string(keyvalue));
            GetToken(configfile, "ROTATE", "angle", keyvalue);
            mainCtx.angle = atoi(keyvalue);
            GetToken(configfile, "ROTATE", "infile", keyvalue);
            mainCtx.srcFile = std::string(keyvalue);
            GetToken(configfile, "ROTATE", "outfile", keyvalue);
            mainCtx.dstFile = std::string(keyvalue);
        }
        break;
        case 'h':
        case '?':
            PrintHelp();
            exit(0);
        }
    }
    return &mainCtx;
}

int main(int argc, char** argv)
{
    ImageUtils::PerfInitFromEnv();
    MainContext* ctx = processCmdline(argc, argv);

    if (ctx->perf)
        ImageUtils::PerfSetEnabled(1);
    if (!ctx->perfTrace.empty())
        ImageUtils::PerfTraceStart(ctx->perfTrace.c_str());

    if (ctx->srcFile.empty() || ctx->dstFile.empty() ||
        ctx->width <= 0 || ctx->height <= 0)
    {
        printf("missing required arguments\n");
        PrintHelp();
        return -1;
    }

    int normalized = ctx->angle % 360;
    if (normalized < 0) normalized += 360;
    if (normalized == 90 || normalized == 270)
    {
        ctx->dstWidth = ctx->height;
        ctx->dstHeight = ctx->width;
    }
    else
    {
        ctx->dstWidth = ctx->width;
        ctx->dstHeight = ctx->height;
    }

    int format = ctx->format;
    unsigned int srcSize = Format::CalculateImageSize(ctx->width, ctx->height, format);
    unsigned int dstSize = Format::CalculateImageSize(ctx->dstWidth, ctx->dstHeight, format);
    unsigned char* srcImage = (unsigned char*)malloc(srcSize);
    unsigned char* dstImage = (unsigned char*)malloc(dstSize);

    Image::ImRead(ctx->srcFile, ctx->width, ctx->height, format, srcImage);

    int ret = 0;
    if (ctx->hw)
    {
        // GPU path: convert source → RGBA, rotate RGBA, convert back
        if (ImageGL::GlInitHeadless() == 0 && ImageGL::GlMakeHeadlessCurrent())
        {
            {
                size_t rgbaSrcSize = static_cast<size_t>(ctx->width) * ctx->height * 4;
                size_t rgbaDstSize = static_cast<size_t>(ctx->dstWidth) * ctx->dstHeight * 4;
                unsigned char* rgbaSrc = (unsigned char*)malloc(rgbaSrcSize);
                unsigned char* rgbaDst = (unsigned char*)malloc(rgbaDstSize);

                if (rgbaSrc && rgbaDst &&
                    ImageGL::GlFormatConvert(srcImage, format, ctx->width, ctx->height, rgbaSrc, Format::IMAGE_FORMAT_RGBA) == 0)
                {
                    ret = Image::ImRotate(ctx->width, ctx->height, rgbaSrc,
                        ctx->dstWidth, ctx->dstHeight, Format::IMAGE_FORMAT_RGBA,
                        ctx->angle, rgbaDst);
                    if (ret == 0)
                    {
                        ret = Image::ImConvertFormat(ctx->dstWidth, ctx->dstHeight,
                            Format::IMAGE_FORMAT_RGBA, rgbaDst, format, dstImage);
                    }
                }
                else
                {
                    printf("GPU conversion failed, fallback to CPU\n");
                    ret = Image::ImRotate(ctx->width, ctx->height, srcImage,
                        ctx->dstWidth, ctx->dstHeight, format, ctx->angle, dstImage);
                }
                free(rgbaSrc);
                free(rgbaDst);
            }
            ImageGL::GlMakeHeadlessNotCurrent();
        }
        else
        {
            printf("GPU init failed, fallback to CPU\n");
            ret = Image::ImRotate(ctx->width, ctx->height, srcImage,
                ctx->dstWidth, ctx->dstHeight, format, ctx->angle, dstImage);
        }
        ImageGL::GlShutdownHeadless();
    }
    else
    {
        ret = Image::ImRotate(ctx->width, ctx->height, srcImage,
            ctx->dstWidth, ctx->dstHeight, format, ctx->angle, dstImage);
    }
    if (ret != 0)
    {
        printf("ImRotate failed: %d\n", ret);
        free(srcImage);
        free(dstImage);
        return ret;
    }

    Image::ImWrite(ctx->dstFile.c_str(), ctx->dstWidth, ctx->dstHeight, format, dstImage);

    printf("rotate %dx%d -> %dx%d (%s) angle=%d ok: %s -> %s\n",
        ctx->width, ctx->height,
        ctx->dstWidth, ctx->dstHeight,
        Format::MapFormatToString(format).c_str(),
        ctx->angle,
        ctx->srcFile.c_str(), ctx->dstFile.c_str());

    free(srcImage);
    free(dstImage);
    if (ImageUtils::PerfIsEnabled())
        ImageUtils::PerfReport();
    if (ImageUtils::PerfTraceIsActive())
        ImageUtils::PerfTraceStop();
    return 0;
}
