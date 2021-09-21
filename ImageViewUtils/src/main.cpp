#include <unistd.h>
#include <string>
#include "cmdline.h"
#include "imagehander.h"
#include "imageutils.h"
#include "inireader.h"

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
    float denoiseFactor=0.0;
    float sharpenFactor=0.0;

    std::string infilename,outfilename,configfile="config.ini";

    parser.add<std::string>("config", 'c', "specify config file", false, configfile);
    parser.add<std::string>("input", 'i', "specify input file", false, infilename);
    parser.add<std::string>("output", 'o', "specify input file", false, outfilename);
    parser.add<int>("swidth", 'w', "specify input file src width",false , srcWidth);
    parser.add<int>("sheight", 'h', "specify input file src heigth",false , srcHeight);
    parser.add<int>("sformat", 'f', "specify input file src foramt",false , srcFormat);
    parser.add<int>("dwidth", 'e', "specify input file dst width",false , dstWidth);
    parser.add<int>("dheight", 'j', "specify input file dst heigth",false , dstHeight);
    parser.add<int>("dformat", 'g', "specify input file dst foramt",false , dstFormat);
    parser.add<int>("process", 'p', "specify file process type",false , processFlag);
    parser.add<float>("denoise", 'd', "specify denoise factor",false , denoiseFactor);
    parser.add<float>("sharpen", 's', "specify sharpen factor",false , sharpenFactor);

    parser.parse_check(argc, argv);

    if(parser.exist("config"))
    {
        char keyvalue[256];
        configfile=parser.get<std::string>("config");
        getToken(configfile,"SRC","infile",keyvalue);
        infilename=std::string(keyvalue);
        getToken(configfile,"SRC","width",keyvalue);
        srcWidth = atoi(keyvalue);
        getToken(configfile,"SRC","height",keyvalue);
        srcHeight = atoi(keyvalue);
        getToken(configfile,"SRC","format",keyvalue);
        srcFormat = mapStringToFormat(std::string(keyvalue));
        getToken(configfile,"DST","outfile",keyvalue);
        outfilename=std::string(keyvalue);
        getToken(configfile,"DST","width",keyvalue);
        dstWidth = atoi(keyvalue);
        getToken(configfile,"DST","height",keyvalue);
        dstHeight = atoi(keyvalue);
        getToken(configfile,"DST","format",keyvalue);
        dstFormat = mapStringToFormat(std::string(keyvalue));
        getToken(configfile,"FLAG","process",keyvalue);
        processFlag=atoi(keyvalue);
        getToken(configfile,"DENOISE","value",keyvalue);
        denoiseFactor=atof(keyvalue);
        getToken(configfile,"SHARPEN","value",keyvalue);
        sharpenFactor=atof(keyvalue);
    }
    else
    {
        srcWidth = parser.get<int>("swidth");
        srcHeight = parser.get<int>("sheight");
        srcFormat = parser.get<int>("sformat");
        dstWidth = parser.get<int>("dwidth");
        dstHeight = parser.get<int>("dheight");
        dstFormat = parser.get<int>("dformat");
        processFlag=parser.get<int>("process");
        denoiseFactor=parser.get<int>("denoise");
        sharpenFactor=parser.get<int>("sharpen");
    }


    p_buffer.srcWidth = srcWidth;
    p_buffer.srcHeight = srcHeight;
    p_buffer.srcFormat = (ImgFormat)srcFormat;
    p_buffer.dstWidth = dstWidth;
    p_buffer.dstHeight = dstHeight;
    p_buffer.dstFormat = (ImgFormat)dstFormat;
    p_buffer.sharpenFactor=sharpenFactor;
    p_buffer.denoiseFactor=denoiseFactor;
    p_buffer.flag=(ImageProcessFlag)processFlag;


    LOGD("src info : widht %d height %d format %d",srcWidth,srcHeight,srcFormat);
    LOGD("dst info : widht %d height %d format %d",dstWidth,dstHeight,dstFormat);
    LOGD("process denoise : %f",denoiseFactor);
    LOGD("process sharpen : %f",sharpenFactor);
    LOGD("process flag : %d",processFlag);

    unsigned int srcSize=caculateImageSize(srcWidth,srcHeight,srcFormat);
    unsigned char* srcImage=(unsigned char*)malloc(srcSize);
    readFileToMem(infilename.c_str(),srcSize,srcImage);
    p_buffer.srcData=srcImage;
    unsigned int dstSize=caculateImageSize(dstWidth,dstHeight,dstFormat);
    unsigned char* dstImage=(unsigned char*)malloc(dstSize);
    p_buffer.dstData=dstImage;

    ImageHander ihander((ImgFormat)srcFormat);
    ihander.ProcessImage(p_buffer);
    readMemToFile(outfilename.c_str(),dstSize,dstImage);

    free(srcImage);
    free(dstImage);
    return 0;
}
