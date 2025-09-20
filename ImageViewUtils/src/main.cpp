#ifdef __linux__ 
#include <sys/time.h>
#include <unistd.h>
#else
#include <io.h>
#endif
#include <stdio.h>
#include <string>
#include "xgetopt.h"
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
    string normal_file;
    string config_file;
    // 0 for compress, 1 for decompress
    int type;
} MainContext;

static int print_help(void)
{
    std::vector<ImgFormat> formatVec = querySupportFormats();
    printf("ImageViewUtils <options>\n");
    printf("   -i input file name\n");
    printf("   -c input config name\n");
    printf("   -t process type, 1 for transfer only\n");
    printf("   --is input setting info,<width>x<height>@<format>\n");
    printf("   -o output file name\n");
    printf("   --os output setting info,<width>x<height>@<format>\n");
    printf("   --pic output normal picture file,such as bmp,ppm\n");
    printf("<options values>\n");
    printf("\tformat :\n");
    for (int i = 0; i < formatVec.size(); i++)
    {
#define ITERM_COUNT_LINE 8
        if (i % ITERM_COUNT_LINE == 0)
            printf("\t\t");
        printf(" %12s ", mapFormatToString(formatVec[i]).c_str());
        if (i % ITERM_COUNT_LINE == (ITERM_COUNT_LINE - 1))
            printf("\n");
    }
    printf("\n");
    printf("<process type values>\n");
    printf("\t\t transfer(1),rotate(2),sharpen(4),denoise(8) \n");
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
    const struct xoption long_opts[] = {
        {"help", xno_argument, NULL, 0}, {"is", xrequired_argument, NULL, 1}, {"os", xrequired_argument, NULL, 2}, {"pic", xrequired_argument, NULL, 3}, {NULL, xno_argument, NULL, 0}};
    int long_index;
    int index = -1;

    while ((c = xgetopt_long_only(argc, argv, "t:o:i:s:d::?", long_opts,
                                 &long_index)) != EOF)
    {
        switch (c)
        {
        case 'i':
            mainCtx.src_file = xoptarg;
            break;
        case 'o':
            mainCtx.dst_file = xoptarg;
            break;
        case 't':
            mainCtx.type = typeMap(xoptarg);
            break;
        case 'c':
        {
            string configfile = xoptarg;
            if (!access(configfile.c_str(), 0))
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
            sscanf(xoptarg, "%dx%d@%s", &mainCtx.src_width,
                   &mainCtx.src_height, format);
            mainCtx.src_format = mapStringToFormat(std::string(format));
        }

        break;
        case 2:
        {
            char format[256] = {};
            sscanf(xoptarg, "%dx%d@%s", &mainCtx.dst_width,
                   &mainCtx.dst_height, format);
            mainCtx.dst_format = mapStringToFormat(std::string(format));
        }
        break;
        case 3:
        {
            mainCtx.normal_file = xoptarg;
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

std::string getSubfix(const std::string &filename)
{
    size_t pos = filename.find_last_of(".");
    return filename.substr(pos, filename.size() - pos);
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
        if (isNormalFormat((ImgFormat)sformat))
        {
            if (sformat == IMAGE_FORMAT_BMP)
            {
                unsigned int imgSize = caculateImageSize(width, height, IMAGE_FORMAT_BGR24);
                unsigned char *image = (unsigned char *)malloc(imgSize);
                BMPHeader header = {};
                readBMPToMem(ctx->src_file.c_str(), image, &header);
                writeMemToFile(ctx->dst_file.c_str(), imgSize, image);
                free(image);
            }
            else if (sformat == IMAGE_FORMAT_PPM)
            {
                unsigned int imgSize = caculateImageSize(width, height, IMAGE_FORMAT_RGB24);
                unsigned char *image = (unsigned char *)malloc(imgSize);
                PPMHeader header = {};
                readPPMToMem(ctx->src_file.c_str(), image, &header);
                writeMemToFile(ctx->dst_file.c_str(), imgSize, image);
                free(image);
            }
            else
            {
                printf("transfer not supported format %s \n", mapFormatToString(sformat).c_str());
                return 0;
            }
        }
        else
        {
            unsigned int srcSize = caculateImageSize(width, height, sformat);
            unsigned char *srcImage = (unsigned char *)malloc(srcSize);
            readFileToMem(ctx->src_file.c_str(), srcSize, srcImage);
            p_buffer.transBuffer.srcData = srcImage;
            unsigned int dstSize = caculateImageSize(width, height, dformat);
            unsigned char *dstImage = (unsigned char *)malloc(dstSize);
            p_buffer.transBuffer.dstData = dstImage;

            ImageHander ihander;
            ihander.ProcessImage(p_buffer);
            writeMemToFile(ctx->dst_file.c_str(), dstSize, dstImage);
            if (ctx->normal_file.empty() == false)
            {
                string subfix = getSubfix(ctx->normal_file);
                // printf("%s subfix %s \n",ctx->normal_file.c_str(),subfix.c_str());
                if (subfix == ".bmp" && dformat == IMAGE_FORMAT_BGRA)
                {
                    BMPHeader header;
                    header.bitCount = 24;
                    header.width = width;
                    header.height = height;
                    writeBMPToFile(ctx->normal_file.c_str(), dstImage, &header);
                }
                if (subfix == ".ppm" && dformat == IMAGE_FORMAT_RGB24)
                {
                    PPMHeader header;
                    header.height = height;
                    header.width = width;
                    header.type = PPMType_FMT_P6;
                    writePPMToFile(ctx->normal_file.c_str(), dstImage, &header);
                }
                if ((subfix == ".jpg" || subfix == ".jpeg") &&
                    (dformat == IMAGE_FORMAT_RGB24 || dformat == IMAGE_FORMAT_RGBA || dformat == IMAGE_FORMAT_RGBX))
                {
                    JPGHeader header;
                    header.height = height;
                    header.width = width;
                    header.bitCount = getImageBitsPerPix(dformat);
                    header.quality = 1;
                    writeJPGToFile(ctx->normal_file.c_str(), dstImage, &header);
                }
            }
            free(srcImage);
            free(dstImage);
        }
    }
    if (p_buffer.processType & IMAGE_PROCESS_SCALE)
    {
    }
    if (p_buffer.processType & IMAGE_PROCESS_ROTATE)
    {
    }
    return 0;
}
