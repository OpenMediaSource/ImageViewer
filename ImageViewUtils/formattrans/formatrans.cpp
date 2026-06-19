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
    int src_format;
    int dst_format;
    string normal_file;
    string config_file;
    bool hw;
} MainContext;

static int print_help(void)
{
    std::vector<int> formatVec = NsFormat::querySupportFormats();
    printf("ImageViewUtils formattrans <options>\n");
    printf("   --in,-i    input file name\n");
    printf("   --out,-o   output file name\n");
    printf("   --size,-s  image size, <width>x<height>\n");
    printf("   --if       input format  (e.g. NV12, RGB24, RGBA)\n");
    printf("   --of       output format (e.g. NV12, RGB24, RGBA)\n");
    printf("   --pic      output normal picture file, e.g. bmp, ppm, jpg\n");
    printf("   --hw       use GPU (OpenGL) for format conversion\n");
    printf("   --cfg      input config file\n");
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
        {"of",   xrequired_argument, NULL, 2},
        {"pic",  xrequired_argument, NULL, 3},
        {"hw",   xno_argument,       NULL, 5},
        {"cfg",  xrequired_argument, NULL, 4},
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
            mainCtx.src_format = NsFormat::mapStringToFormat(std::string(xoptarg));
            break;
        case 2: // --of
            mainCtx.dst_format = NsFormat::mapStringToFormat(std::string(xoptarg));
            break;
        case 3: // --pic
            mainCtx.normal_file = xoptarg;
            break;
        case 5: // --hw
            mainCtx.hw = true;
            break;
        case 4: // --cfg
        {
            string configfile = xoptarg;
            if (access(configfile.c_str(), 0))
                break;
            char keyvalue[256] = {};

            getToken(configfile, "TRANSFER", "width", keyvalue);
            mainCtx.width = atoi(keyvalue);
            getToken(configfile, "TRANSFER", "height", keyvalue);
            mainCtx.height = atoi(keyvalue);

            getToken(configfile, "TRANSFER", "srcFormat", keyvalue);
            mainCtx.src_format = NsFormat::mapStringToFormat(std::string(keyvalue));
            getToken(configfile, "TRANSFER", "dstFormat", keyvalue);
            mainCtx.dst_format = NsFormat::mapStringToFormat(std::string(keyvalue));
            getToken(configfile, "TRANSFER", "infile", keyvalue);
            mainCtx.src_file = std::string(keyvalue);
            getToken(configfile, "TRANSFER", "outfile", keyvalue);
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

std::string getSubfix(const std::string& filename)
{
    size_t pos = filename.find_last_of(".");
    return filename.substr(pos, filename.size() - pos);
}

int main(int argc, char** argv)
{
    MainContext* ctx = processCmdline(argc, argv);

    if (ctx->src_file.empty() || ctx->dst_file.empty() || ctx->width <= 0 || ctx->height <= 0)
    {
        print_help();
        return 1;
    }

    int width   = ctx->width;
    int height  = ctx->height;
    int sformat = (NsFormat::ImgFormat)ctx->src_format;
    int dformat = (NsFormat::ImgFormat)ctx->dst_format;

    unsigned char* srcImage = NULL;
    unsigned char* dstImage = NULL;
    NsImage::Mat image(0, 0, 0);
    bool allocSrc = false;

    if (NsFormat::isNormalFormat((NsFormat::ImgFormat)sformat))
    {
        if (sformat == NsFormat::IMAGE_FORMAT_BMP ||
            sformat == NsFormat::IMAGE_FORMAT_PPM ||
            sformat == NsFormat::IMAGE_FORMAT_JPEG)
        {
            image = NsImage::ImRead(ctx->src_file);
            if (image.channels() == 3)
                sformat = NsFormat::IMAGE_FORMAT_RGB24;
            else if (image.channels() == 4)
                sformat = NsFormat::IMAGE_FORMAT_RGBA;
            srcImage = image.data();
        }
        else
        {
            printf("transfer not supported format %s\n",
                   NsFormat::mapFormatToString(sformat).c_str());
            glShutdownHeadless();
            return 1;
        }
    }
    else
    {
        unsigned int srcSize = NsFormat::caculateImageSize(width, height, sformat);
        srcImage = (unsigned char*)malloc(srcSize);
        NsImage::ImRead(ctx->src_file, width, height, sformat, srcImage);
        allocSrc = true;
    }

    unsigned int dstSize = NsFormat::caculateImageSize(width, height, dformat);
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
        if (glInitHeadless() == 0 && glMakeHeadlessCurrent())
        {
            GLFormatConverter gpuConverter;
            unsigned char* rgbaBuf = (unsigned char*)malloc(static_cast<size_t>(width) * height * 4);
            if (rgbaBuf && gpuConverter.convert(srcImage, sformat, width, height, rgbaBuf))
            {
                if (dformat == NsFormat::IMAGE_FORMAT_RGBA)
                {
                    memcpy(dstImage, rgbaBuf, static_cast<size_t>(width) * height * 4);
                }
                else
                {
                    NsImage::ImConvert(width, height, NsFormat::IMAGE_FORMAT_RGBA,
                                       rgbaBuf, dformat, dstImage);
                }
            }
            else
            {
                printf("GPU conversion failed, fallback to CPU\n");
                NsImage::ImConvert(width, height, sformat, srcImage, dformat, dstImage);
            }
            free(rgbaBuf);
            glMakeHeadlessNotCurrent();
        }
        else
        {
            printf("GPU init failed, fallback to CPU\n");
            NsImage::ImConvert(width, height, sformat, srcImage, dformat, dstImage);
        }
        glShutdownHeadless();
    }
    else
    {
        NsImage::ImConvert(width, height, sformat, srcImage, dformat, dstImage);
    }
    NsImage::ImWrite(ctx->dst_file.c_str(), width, height, dformat, dstImage);

    if (!ctx->normal_file.empty())
    {
        string subfix = getSubfix(ctx->normal_file);
        if (subfix == ".bmp" && dformat == NsFormat::IMAGE_FORMAT_RGBA)
        {
            NsImage::Mat img(width, height, NsFormat::IMAGE_FORMAT_RGBA, dstImage);
            NsImage::ImWrite(ctx->normal_file.c_str(), img, NsFormat::IMAGE_FORMAT_BMP);
        }
        else if (subfix == ".ppm" && dformat == NsFormat::IMAGE_FORMAT_RGB24)
        {
            NsImage::Mat img(width, height, NsFormat::IMAGE_FORMAT_RGB24, dstImage);
            NsImage::ImWrite(ctx->normal_file.c_str(), img, NsFormat::IMAGE_FORMAT_PPM);
        }
        else if ((subfix == ".jpg" || subfix == ".jpeg") &&
                 (dformat == NsFormat::IMAGE_FORMAT_RGB24 ||
                  dformat == NsFormat::IMAGE_FORMAT_RGBA ||
                  dformat == NsFormat::IMAGE_FORMAT_RGBX))
        {
            if (dformat == NsFormat::IMAGE_FORMAT_RGB24)
            {
                NsImage::Mat img(width, height, NsFormat::IMAGE_FORMAT_RGB24, dstImage);
                NsImage::ImWrite(ctx->normal_file.c_str(), img, NsFormat::IMAGE_FORMAT_JPEG);
            }
            else
            {
                NsImage::Mat img(width, height, NsFormat::IMAGE_FORMAT_RGBA, dstImage);
                NsImage::ImWrite(ctx->normal_file.c_str(), img, NsFormat::IMAGE_FORMAT_JPEG);
            }
        }
    }

    if (srcImage && allocSrc)
        free(srcImage);
    if (dstImage)
        free(dstImage);
    return 0;
}
