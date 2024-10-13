#include <unistd.h>
#include <string>
#include <getopt.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdio.h>
#include "imagehander.h"
#include "imageutils.h"
#include "inireader.h"
#include "log.h"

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
    string bmp_file;
    string config_file;
    // 0 for compress, 1 for decompress
    int type;
} MainContext;

static int print_help(void)
{
    printf("ImageViewUtils <options>\n");
    printf("   -i input file name\n");
    printf("   -c input config name\n");
    printf("   -t process type, 1 for transfer only\n");
    printf("   --is input setting info,<width>x<height>@<format>\n");
    printf("   -o output file name\n");
    printf("   --os output setting info,<width>x<height>@<format>\n");
    printf("   --bmp output bmp file\n");
    printf("<options values>\n");
    printf(
        "\tformat :\n"
        "\t\tRGB24,RGBA,BGRA,ARGB,ABGR,RGBX,BGRX\n"
        "\t\tXRGB,XBGR,RGBP,BGRP,BGR565,RGB565\n"
        "\t\tARGB64,ABGR64,AR30,AB30,A1RGB5,X1RGB5,ARGB4,XRGB4\n"
        "\t\tRAW8_RGGB,RAW8_GBGR,RAW8_BGGR,RAW8_GBRG\n"
        "\t\tRAW10_RGGB,RAW10_GBGR,RAW10_BGGR,RAW12_GBRG\n"
        "\t\tRAW12_RGGB,RAW12_GBGR,RAW12_BGGR,RAW12_GBRG\n"
        "\t\tRAW16_RGGB,RAW16_GBGR,RAW16_BGGR,RAW16_GBRG\n"
        "\t\tYUV,AYUV,444P,YV24,YV32,Y410,Y416,YUY2\n"
        "\t\tVYUY,YVYU,P208,422H,Y210,Y216,YV16,P010\n"
        "\t\tP016,NV12,NV21,YV12,I420,I010,422V,NV11\n"
        "\t\t411P,411R\n");
    printf("<process type values>\n");
    printf("\t\t transfer,rotate,sharpen,denoise \n");
    printf("<env values>\n");
    printf("export or set LOG_LEVEL=X to confirm log level \n");
    return 0;
}
static int typeMap(const char *type)
{
    int ret = 0;
    if (strcasecmp(type, "transfer") == 0 || atoi(type) == IMAGE_PROCESS_TRANFER)
        ret = IMAGE_PROCESS_TRANFER;
    else if (strcasecmp(type, "rotate") == 0 || atoi(type) == IMAGE_PROCESS_ROTATE)
        ret = IMAGE_PROCESS_ROTATE;
    else if (strcasecmp(type, "sharpen") == 0 || atoi(type) == IMAGE_PROCESS_SHARPEN)
        ret = IMAGE_PROCESS_SHARPEN;
    else if (strcasecmp(type, "denoise") == 0 || atoi(type) == IMAGE_PROCESS_DENOISE)
        ret = IMAGE_PROCESS_DENOISE;
    return ret;
}
static MainContext *processCmdline(int argc, char *argv[])
{
    static MainContext mainCtx;
    mainCtx.type = IMAGE_PROCESS_TRANFER;
    int c;
    const struct option long_opts[] = {
        {"help", no_argument, NULL, 0}, {"is", required_argument, NULL, 1}, {"os", required_argument, NULL, 2}, {"bmp", required_argument, NULL, 3}, {NULL, no_argument, NULL, 0}};
    int long_index;
    int index = -1;

    while ((c = getopt_long_only(argc, argv, "t:o:i:s:d::?", long_opts,
                                 &long_index)) != EOF)
    {
        switch (c)
        {
        case 'i':
            mainCtx.src_file = optarg;
            break;
        case 'o':
            mainCtx.dst_file = optarg;
            break;
        case 't':
            mainCtx.type = typeMap(optarg);
            break;
        case 'c':
        {
            string configfile = optarg;
            if (!access(configfile.c_str(), F_OK))
                break;
            char keyvalue[256] = {};
            getToken(configfile, "TYPE", "process", keyvalue);
            mainCtx.type = atoi(keyvalue);
            getToken(configfile, "TRANSFER", "width", keyvalue);
            mainCtx.src_width = mainCtx.dst_width = atoi(keyvalue);
            getToken(configfile, "TRANSFER", "height", keyvalue);
            mainCtx.src_height = mainCtx.dst_height = atoi(keyvalue);

            getToken(configfile, "TRANSFER", "srcFormat", keyvalue);
            mainCtx.src_format = mapStringToFormat(std::string(keyvalue));
            getToken(configfile, "TRANSFER", "dstFormat", keyvalue);
            mainCtx.dst_format = mapStringToFormat(std::string(keyvalue));
            getToken(configfile, "TRANSFER", "infile", keyvalue);
            mainCtx.src_file = std::string(keyvalue);
            getToken(configfile, "TRANSFER", "outfile", keyvalue);
            mainCtx.dst_file = std::string(keyvalue);
        }
        break;
        case 1:
        {
            char format[256] = {};
            sscanf(optarg, "%dx%d@%s", &mainCtx.src_width,
                   &mainCtx.src_height, format);
            mainCtx.src_format = mapStringToFormat(std::string(format));
        }

        break;
        case 2:
        {
            char format[256] = {};
            sscanf(optarg, "%dx%d@%s", &mainCtx.dst_width,
                   &mainCtx.dst_height, format);
            mainCtx.dst_format = mapStringToFormat(std::string(format));
        }
        break;
        case 3:
        {
            mainCtx.bmp_file = optarg;
        }
        break;
        case ':':
        case 0:
        case '?':
            print_help();
            exit(0);
        }
    }
    return &mainCtx;
}

int main(int argc, char **argv)
{
    ProcessParamsBuffer p_buffer;
    MainContext *ctx = processCmdline(argc, argv);
    p_buffer.processType = (ImageProcessType)ctx->type;

    if (p_buffer.processType & IMAGE_PROCESS_TRANFER)
    {

        int width = p_buffer.transBuffer.width = ctx->src_width;
        int height = p_buffer.transBuffer.height = ctx->src_height;

        int sformat = p_buffer.transBuffer.srcFormat = (ImgFormat)ctx->src_format;
        int dformat = p_buffer.transBuffer.dstFormat = (ImgFormat)ctx->dst_format;

        unsigned int srcSize = caculateImageSize(width, height, sformat);
        unsigned char *srcImage = (unsigned char *)malloc(srcSize);
        readFileToMem(ctx->src_file.c_str(), srcSize, srcImage);
        p_buffer.transBuffer.srcData = srcImage;
        unsigned int dstSize = caculateImageSize(width, height, dformat);
        unsigned char *dstImage = (unsigned char *)malloc(dstSize);
        p_buffer.transBuffer.dstData = dstImage;

        ImageHander ihander;
        ihander.ProcessImage(p_buffer);
        readMemToFile(ctx->dst_file.c_str(), dstSize, dstImage);
        if(ctx->bmp_file.empty()==false && dformat==IMAGE_FORMAT_RGB24)
        {
            BMPHeader header;
            header.bmpInfoHeader.biBitCount=8;
            header.bmpInfoHeader.biWidth=width;
            header.bmpInfoHeader.biHeight=height;
            header.bmpInfoHeader.biPlanes=1;
            header.bmpInfoHeader.biCompression=0;
            writeBMPToFile(ctx->bmp_file.c_str(),dstImage,&header);
        }
        free(srcImage);
        free(dstImage);
    }
    if (p_buffer.processType & IMAGE_PROCESS_SCALE)
    {
    }
    if (p_buffer.processType & IMAGE_PROCESS_ROTATE)
    {
    }
    return 0;
}
