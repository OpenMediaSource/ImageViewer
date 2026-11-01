#ifdef __linux__
#include <sys/time.h>
#include <unistd.h>
#else
#include <io.h>
#endif
#include <stdio.h>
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
    int srcFormat;
    int dstFormat;
    string normalFile;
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
    printf("ImageViewUtils formattrans <options>\n");
    printf("   --in,-i    input file name\n");
    printf("   --out,-o   output file name\n");
    printf("   --size,-s  image size, <width>x<height>\n");
    printf("   --if       input format  (e.g. NV12, RGB24, RGBA)\n");
    printf("   --of       output format (e.g. NV12, RGB24, RGBA)\n");
    printf("   --matrix   YUV<->RGB color matrix: bt601 (default), bt709, bt2020\n");
    printf("   --pic      output normal picture file, e.g. bmp, ppm, jpg\n");
    printf("   --hw       use GPU (OpenGL) for format conversion\n");
    printf("   --cfg      input config file\n");
    printf("   --perf     print timing statistics when finished\n");
    printf("   --perf-trace <file> record a Perfetto/Chrome JSON trace\n");
    printf("   --help,-h  show this help\n");
    printf("\n<examples>\n");
    printf("  YUV to RGB  : formattrans -i input.nv12 -s 1920x1080 --if NV12 --of RGBA -o output.rgba\n");
    printf("  RGB to YUV  : formattrans -i input.rgba -s 1920x1080 --if RGBA --of NV12 -o output.yuv\n");
    printf("  with preview: formattrans -i input.nv12 -s 3840x2160 --if NV12 --of RGB24 -o out.rgb --pic preview.jpg\n");
    printf("  config file : formattrans --cfg transfer.ini\n");
    printf("\n<supported formats>\n");
    for (int i = 0; i < (int)formatVec.size(); i++)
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
        {"help", xno_argument,       NULL, 'h'},
        {"in",   xrequired_argument, NULL, 'i'},
        {"out",  xrequired_argument, NULL, 'o'},
        {"size", xrequired_argument, NULL, 's'},
        {"if",   xrequired_argument, NULL, 1},
        {"of",   xrequired_argument, NULL, 2},
        {"pic",  xrequired_argument, NULL, 3},
        {"hw",   xno_argument,       NULL, 5},
        {"cfg",  xrequired_argument, NULL, 4},
        {"perf", xno_argument,       NULL, 6},
        {"perf-trace", xrequired_argument, NULL, 7},
        {"matrix", xrequired_argument, NULL, 8},
        {NULL, xno_argument, NULL, 0}
    };
    int longIndex;

    while ((c = xgetopt_long(argc, argv, "i:o:s:h?", longOpts, &longIndex)) != EOF)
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
            mainCtx.srcFormat = Format::MapStringToFormat(std::string(xoptarg));
            break;
        case 2: // --of
            mainCtx.dstFormat = Format::MapStringToFormat(std::string(xoptarg));
            break;
        case 3: // --pic
            mainCtx.normalFile = xoptarg;
            break;
        case 5: // --hw
            mainCtx.hw = true;
            break;
        case 6: // --perf
            mainCtx.perf = true;
            break;
        case 7: // --perf-trace
            mainCtx.perfTrace = xoptarg;
            break;
        case 8: // --matrix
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
        case 4: // --cfg
        {
            string configfile = xoptarg;
            if (access(configfile.c_str(), 0))
                break;
            char keyvalue[256] = {};

            GetToken(configfile, "TRANSFER", "width", keyvalue);
            mainCtx.width = atoi(keyvalue);
            GetToken(configfile, "TRANSFER", "height", keyvalue);
            mainCtx.height = atoi(keyvalue);

            GetToken(configfile, "TRANSFER", "srcFormat", keyvalue);
            mainCtx.srcFormat = Format::MapStringToFormat(std::string(keyvalue));
            GetToken(configfile, "TRANSFER", "dstFormat", keyvalue);
            mainCtx.dstFormat = Format::MapStringToFormat(std::string(keyvalue));
            GetToken(configfile, "TRANSFER", "infile", keyvalue);
            mainCtx.srcFile = std::string(keyvalue);
            GetToken(configfile, "TRANSFER", "outfile", keyvalue);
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

std::string GetExtension(const std::string& filename)
{
    size_t pos = filename.find_last_of(".");
    return filename.substr(pos, filename.size() - pos);
}

int main(int argc, char** argv)
{
    ImageUtils::PerfInitFromEnv();
    MainContext* ctx = processCmdline(argc, argv);

    if (ctx->perf)
        ImageUtils::PerfSetEnabled(1);
    if (!ctx->perfTrace.empty())
        ImageUtils::PerfTraceStart(ctx->perfTrace.c_str());

    if (ctx->srcFile.empty() || ctx->dstFile.empty() || ctx->width <= 0 || ctx->height <= 0)
    {
        PrintHelp();
        return 1;
    }

    int width   = ctx->width;
    int height  = ctx->height;
    int sformat = (Format::ImgFormat)ctx->srcFormat;
    int dformat = (Format::ImgFormat)ctx->dstFormat;

    unsigned char* srcImage = NULL;
    unsigned char* dstImage = NULL;
    Image::Mat image(0, 0, 0);
    bool allocSrc = false;

    if (Format::IsNormalFormat((Format::ImgFormat)sformat))
    {
        if (sformat == Format::IMAGE_FORMAT_BMP ||
            sformat == Format::IMAGE_FORMAT_PPM ||
            sformat == Format::IMAGE_FORMAT_JPEG)
        {
            image = Image::ImRead(ctx->srcFile);
            if (image.Channels() == 3)
                sformat = Format::IMAGE_FORMAT_RGB24;
            else if (image.Channels() == 4)
                sformat = Format::IMAGE_FORMAT_RGBA;
            srcImage = image.Data();
        }
        else
        {
            printf("transfer not supported format %s\n",
                   Format::MapFormatToString(sformat).c_str());
            ImageGL::GlShutdownHeadless();
            return 1;
        }
    }
    else
    {
        unsigned int srcSize = Format::CalculateImageSize(width, height, sformat);
        srcImage = (unsigned char*)malloc(srcSize);
        Image::ImRead(ctx->srcFile, width, height, sformat, srcImage);
        allocSrc = true;
    }

    unsigned int dstSize = Format::CalculateImageSize(width, height, dformat);
    dstImage = (unsigned char*)malloc(dstSize);
    if (!dstImage)
    {
        printf("malloc dst buffer failed, size=%u\n", dstSize);
        if (srcImage && allocSrc) free(srcImage);
        return 1;
    }

    if (ctx->hw)
    {
        // GPU-accelerated path: convert source → RGBA on GPU, then to destination
        if (ImageGL::GlInitHeadless() == 0 && ImageGL::GlMakeHeadlessCurrent())
        {
            {
                unsigned char* rgbaBuf = (unsigned char*)malloc(static_cast<size_t>(width) * height * 4);
                if (rgbaBuf && ImageGL::GlFormatConvert(srcImage, sformat, width, height, rgbaBuf, Format::IMAGE_FORMAT_RGBA) == 0)
                {
                    if (dformat == Format::IMAGE_FORMAT_RGBA)
                    {
                        memcpy(dstImage, rgbaBuf, static_cast<size_t>(width) * height * 4);
                    }
                    else
                    {
                        Image::ImConvertFormat(width, height, Format::IMAGE_FORMAT_RGBA,
                                           rgbaBuf, dformat, dstImage);
                    }
                }
                else
                {
                    printf("GPU conversion failed, fallback to CPU\n");
                    Image::ImConvertFormat(width, height, sformat, srcImage, dformat, dstImage);
                }
                free(rgbaBuf);
            }
            ImageGL::GlMakeHeadlessNotCurrent();
        }
        else
        {
            printf("GPU init failed, fallback to CPU\n");
            Image::ImConvertFormat(width, height, sformat, srcImage, dformat, dstImage);
        }
        ImageGL::GlShutdownHeadless();
    }
    else
    {
        Image::ImConvertFormat(width, height, sformat, srcImage, dformat, dstImage);
    }
    Image::ImWrite(ctx->dstFile.c_str(), width, height, dformat, dstImage);

    if (!ctx->normalFile.empty())
    {
        string extension = GetExtension(ctx->normalFile);
        if (extension == ".bmp" && dformat == Format::IMAGE_FORMAT_RGBA)
        {
            Image::Mat img(width, height, Format::IMAGE_FORMAT_RGBA, dstImage);
            Image::ImWrite(ctx->normalFile.c_str(), img, Format::IMAGE_FORMAT_BMP);
        }
        else if (extension == ".ppm" && dformat == Format::IMAGE_FORMAT_RGB24)
        {
            Image::Mat img(width, height, Format::IMAGE_FORMAT_RGB24, dstImage);
            Image::ImWrite(ctx->normalFile.c_str(), img, Format::IMAGE_FORMAT_PPM);
        }
        else if ((extension == ".jpg" || extension == ".jpeg") &&
                 (dformat == Format::IMAGE_FORMAT_RGB24 ||
                  dformat == Format::IMAGE_FORMAT_RGBA ||
                  dformat == Format::IMAGE_FORMAT_RGBX))
        {
            if (dformat == Format::IMAGE_FORMAT_RGB24)
            {
                Image::Mat img(width, height, Format::IMAGE_FORMAT_RGB24, dstImage);
                Image::ImWrite(ctx->normalFile.c_str(), img, Format::IMAGE_FORMAT_JPEG);
            }
            else
            {
                Image::Mat img(width, height, Format::IMAGE_FORMAT_RGBA, dstImage);
                Image::ImWrite(ctx->normalFile.c_str(), img, Format::IMAGE_FORMAT_JPEG);
            }
        }
    }

    if (srcImage && allocSrc)
        free(srcImage);
    if (dstImage)
        free(dstImage);
    if (ImageUtils::PerfIsEnabled())
        ImageUtils::PerfReport();
    if (ImageUtils::PerfTraceIsActive())
        ImageUtils::PerfTraceStop();
    return 0;
}
