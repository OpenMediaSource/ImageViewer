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
    string normal_file;
    string config_file;
} MainContext;

static int print_help(void)
{
    std::vector<int> formatVec = NsFormat::querySupportFormats();
    printf("ImageViewUtils <options>\n");
    printf("   --in,-i input file name\n");
    printf("   --cfg input config name\n");
    printf("   --is input setting info,<width>x<height>@<format>\n");
    printf("   --out,-o output file name\n");
    printf("   --os output setting info,<width>x<height>@<format>\n");
    printf("   --pic output normal picture file,such as bmp,ppm\n");
    printf("<options values>\n");
    printf("\tformat :\n");
    for (int i = 0; i < formatVec.size(); i++)
    {
#define ITERM_COUNT_LINE 8
        if (i % ITERM_COUNT_LINE == 0)
            printf("\t\t");
        printf(" %12s ", NsFormat::mapFormatToString(formatVec[i]).c_str());
        if (i % ITERM_COUNT_LINE == (ITERM_COUNT_LINE - 1))
            printf("\n");
    }
    printf("\n");
    printf("<env values>\n");
    printf("export or set LOG_LEVEL=X to confirm log level \n");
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
        {"pic", xrequired_argument, NULL, 5},
        {"cfg", xrequired_argument, NULL, 6},
        {NULL, xno_argument, NULL, 0} };
    int long_index;
    int index = -1;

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
        {
            mainCtx.dst_file = xoptarg;
        }
        break;
        case 5:
        {
            mainCtx.normal_file = xoptarg;
        }
        break;
        case 6:
        {
            string configfile = xoptarg;
            if (!access(configfile.c_str(), 0))
                break;
            char keyvalue[256] = {};
            getToken(configfile, "TRANSFER", "width", keyvalue);
            mainCtx.src_width = mainCtx.dst_width = atoi(keyvalue);
            getToken(configfile, "TRANSFER", "height", keyvalue);
            mainCtx.src_height = mainCtx.dst_height = atoi(keyvalue);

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
        case 0:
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
    // Initialize headless OpenGL context for GPU-accelerated format conversion
    if (glInitHeadless() != 0) {
        fprintf(stderr, "WARNING: GPU OpenGL init failed, falling back to CPU conversion\n");
    }

    MainContext* ctx = processCmdline(argc, argv);
    int width = ctx->src_width;
    int height = ctx->src_height;
    int sformat = (NsFormat::ImgFormat)ctx->src_format;
    int dformat = (NsFormat::ImgFormat)ctx->dst_format;
    unsigned char* srcImage = NULL;
    unsigned char* dstImage = NULL;
    NsImage::Mat image(0,0,0);
    bool allocSrc = false, allocDst = true;
    if (NsFormat::isNormalFormat((NsFormat::ImgFormat)sformat))
    {
        if (sformat == NsFormat::IMAGE_FORMAT_BMP || sformat == NsFormat::IMAGE_FORMAT_PPM || sformat == NsFormat::IMAGE_FORMAT_JPEG)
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
            printf("transfer not supported format %s \n", NsFormat::mapFormatToString(sformat).c_str());
            return 0;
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
    NsImage::ImConvert(width, height, sformat, srcImage, dformat, dstImage);
    NsImage::ImWrite(ctx->dst_file.c_str(), width, height, dformat, dstImage);
    if (ctx->normal_file.empty() == false)
    {
        string subfix = getSubfix(ctx->normal_file);
        // printf("%s subfix %s \n",ctx->normal_file.c_str(),subfix.c_str());
        if (subfix == ".bmp" && dformat == NsFormat::IMAGE_FORMAT_RGBA)
        {
            NsImage::Mat image(width, height, NsFormat::IMAGE_FORMAT_RGBA, dstImage);
            NsImage::ImWrite(ctx->dst_file.c_str(), image, NsFormat::IMAGE_FORMAT_BMP);
        }
        if (subfix == ".ppm" && dformat == NsFormat::IMAGE_FORMAT_RGB24)
        {
            NsImage::Mat image(width, height, NsFormat::IMAGE_FORMAT_RGB24, dstImage);
            NsImage::ImWrite(ctx->dst_file.c_str(), image, NsFormat::IMAGE_FORMAT_PPM);
        }
        if ((subfix == ".jpg" || subfix == ".jpeg") &&
            (dformat == NsFormat::IMAGE_FORMAT_RGB24 || dformat == NsFormat::IMAGE_FORMAT_RGBA || dformat == NsFormat::IMAGE_FORMAT_RGBX))
        {
            if (dformat == NsFormat::IMAGE_FORMAT_RGB24)
            {
                NsImage::Mat image(width, height, NsFormat::IMAGE_FORMAT_RGB24, dstImage);
                NsImage::ImWrite(ctx->dst_file.c_str(), image, NsFormat::IMAGE_FORMAT_JPEG);
            }
            else
            {
                NsImage::Mat image(width, height, NsFormat::IMAGE_FORMAT_RGBA, dstImage);
                NsImage::ImWrite(ctx->dst_file.c_str(), image, NsFormat::IMAGE_FORMAT_JPEG);
            }
        }
    }
    if (srcImage && allocSrc)
        free(srcImage);
    if (dstImage && allocDst)
        free(dstImage);

    glShutdownHeadless();
    return 0;
}
