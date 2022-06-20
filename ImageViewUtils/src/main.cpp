#include <unistd.h>
#include <string>
#include "cmdline.h"
#include "imagehander.h"
#include "imageutils.h"
#include "inireader.h"
#include "log.h"

int main(int argc, char **argv)
{
    ProcessParamsBuffer p_buffer;
    cmdline::parser parser;

    char keyvalue[256];

    std::string infilename,outfilename,configfile="config.ini";

    parser.add<std::string>("config", 'c', "specify config file", false, configfile);

    parser.parse_check(argc, argv);

    if(configfile.empty()==true)
        return -1;
    if(parser.exist("config"))
        configfile=parser.get<std::string>("config");
    getToken(configfile,"TYPE","process",keyvalue);
    p_buffer.processType=(ImageProcessType)atoi(keyvalue);

    if(p_buffer.processType & IMAGE_PROCESS_TRANFER)
    {
        int width,height;
        int srcFormat,dstFormat;
        getToken(configfile,"TRANSFER","width",keyvalue);
        p_buffer.transBuffer.width =width= atoi(keyvalue);
        getToken(configfile,"TRANSFER","height",keyvalue);
        p_buffer.transBuffer.height=height= atoi(keyvalue);

        getToken(configfile,"TRANSFER","srcFormat",keyvalue);
        srcFormat=p_buffer.transBuffer.srcFormat= (ImgFormat)mapStringToFormat(std::string(keyvalue));
        getToken(configfile,"TRANSFER","dstFormat",keyvalue);
        dstFormat=p_buffer.transBuffer.dstFormat = (ImgFormat)mapStringToFormat(std::string(keyvalue));

        getToken(configfile,"TRANSFER","infile",keyvalue);
        infilename=std::string(keyvalue);
        unsigned int srcSize=caculateImageSize(width,height,srcFormat);
        unsigned char* srcImage=(unsigned char*)malloc(srcSize);
        readFileToMem(infilename.c_str(),srcSize,srcImage);
        p_buffer.transBuffer.srcData=srcImage;
        getToken(configfile,"TRANSFER","outfile",keyvalue);
        outfilename=std::string(keyvalue);
        unsigned int dstSize=caculateImageSize(width,height,dstFormat);
        unsigned char* dstImage=(unsigned char*)malloc(dstSize);
        p_buffer.transBuffer.dstData=dstImage;

        ImageHander ihander((ImgFormat)srcFormat);
        ihander.ProcessImage(p_buffer);
        readMemToFile(outfilename.c_str(),dstSize,dstImage);
        free(srcImage);
        free(dstImage);
    }
    if(p_buffer.processType & IMAGE_PROCESS_SCALE )
    {
    }
    if(p_buffer.processType & IMAGE_PROCESS_ROTATE )
    {

    }
    return 0;
}
