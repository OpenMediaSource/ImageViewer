#include <unistd.h>
#include "cmdline.h"
#include "imagehander.h"

int readFileToMem(const char* filename,int size,unsigned char *image)
{
    if(image==nullptr)
    {
        printf("image ptr is null \n");
        return -1;
    }

    if(access(filename,F_OK))
    {
        printf("file %s not exsist\n", filename);
    }
    FILE *fd = fopen(filename, "rb");
    if (fd == NULL)
    {
        perror("open failed!");
        exit(1);
    }
    size_t read_size=fread(image, size, 1, fd);
    if ( read_size< 0)
    {
        printf("read file %s failed\n", filename);
        return -2;
    }
    return 0;
}
int readMemToFile(const char* filename,int size,unsigned char *image)
{
    if(image==nullptr)
    {
        printf("image ptr is null \n");
        return -1;
    }
    FILE *fd = fopen(filename, "rb");
    if (fd == NULL)
    {
        perror("open failed!");
        exit(1);
    }
    size_t write_size=fwrite(image, size, 1, fd);
    if ( write_size< 0)
    {
        printf("write file %s failed\n", filename);
        return -2;
    }
    return 0;
}
int main(int argc, char **argv)
{
    ProcessParamsBuffer p_buffer;
    cmdline::parser parser;

    int srcWidth = 640;
    int srcHeight = 480;
    int srcFormat = IMAGE_FORMAT_RGBA;
    int dstWidth = 640;
    int dstHeight = 480;
    int dstFormat = IMAGE_FORMAT_YUV;
    int processFlag=IMAGE_PROCESS_TRANFER;
    std::string infilename,outfilename;

    parser.add<std::string>("input", 'i', "specify input file", false, infilename);
    parser.add<std::string>("output", 'o', "specify input file", false, outfilename);
    parser.add<int>("swidth", 'w', "specify input file src width",false , srcWidth);
    parser.add<int>("sheight", 'h', "specify input file src heigth",false , srcHeight);
    parser.add<int>("sformat", 'f', "specify input file src foramt",false , srcFormat);
    parser.add<int>("dwidth", 'e', "specify input file src width",false , dstWidth);
    parser.add<int>("dheight", 'j', "specify input file src heigth",false , dstHeight);
    parser.add<int>("dformat", 'g', "specify input file src foramt",false , dstFormat);
    parser.add<int>("process", 'p', "specify file process type",false , processFlag);

    parser.parse_check(argc, argv);

    srcWidth = parser.get<int>("swidth");
    srcHeight = parser.get<int>("sheight");
    srcFormat = parser.get<int>("sformat");
    dstWidth = parser.get<int>("dwidth");
    dstHeight = parser.get<int>("dheight");
    dstFormat = parser.get<int>("dformat");
    processFlag=parser.get<int>("process");

    p_buffer.srcWidth = srcWidth;
    p_buffer.srcHeight = srcHeight;
    p_buffer.srcFormat = (ImgFormat)srcFormat;
    p_buffer.dstWidth = dstWidth;
    p_buffer.dstHeight = dstHeight;
    p_buffer.dstFormat = (ImgFormat)dstFormat;
    p_buffer.flag=(ImageProcessFlag)processFlag;

    int srcSize=caculateImageSize(srcWidth,srcHeight,srcFormat);
    unsigned char* srcImage=(unsigned char*)malloc(srcSize);
    readFileToMem(infilename.c_str(),srcSize,srcImage);
    p_buffer.srcData=srcImage;
    int dstSize=caculateImageSize(dstWidth,dstHeight,dstFormat);
    unsigned char* dstImage=(unsigned char*)malloc(dstSize);
    p_buffer.dstData=dstImage;

    ImageHander ihander((ImgFormat)srcFormat);
    ihander.ProcessImage(p_buffer);
    readMemToFile(outfilename.c_str(),dstSize,dstImage);

    return 0;
}
