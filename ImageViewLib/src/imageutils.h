#ifndef IMAGEUTILS_H
#define IMAGEUTILS_H

#include <iostream>
#include <memory>
#include <vector>
#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#include <unistd.h>
#else
#include <io.h>
#include <windows.h>
#endif
#include "imagestruct.h"

using namespace std;
#if 1
enum PPMType
{
    PPMType_FMT_P1,
    PPMType_FMT_P2,
    PPMType_FMT_P3,
    PPMType_FMT_P4,
    PPMType_FMT_P5,
    PPMType_FMT_P6
};
typedef struct _BaseHeader
{
    uint32_t width;
    uint32_t height;
    uint32_t bitCount;
}BaseHeader;
typedef struct _PPMHeader:BaseHeader
{
    int type;// [0,5] for [P1,P2,P3,P4,P5,P6]
}PPMHeader;
typedef struct _JPGHeader:BaseHeader
{
    int quality;
}JPGHeader;
typedef struct _BMPHeader:BaseHeader
{
    uint32_t imageSize;
}BMPHeader;
typedef struct _TIFFHeader:BaseHeader
{

}TIFFHeader;
typedef struct _GIFHeader:BaseHeader
{

}GIFHeader;
typedef struct _PNGHeader:BaseHeader
{

}PNGHeader;
int readPNGToMem(const char* filename,unsigned char *&image,PNGHeader* header);
int writePNGToFile(const char* filename,unsigned char *image,PNGHeader* header);
int readJPGToMem(const char* filename,unsigned char *&image,JPGHeader* header);
int writeJPGToFile(const char* filename,unsigned char *image,JPGHeader* header);
int readPPMToMem(const char* filename,unsigned char *&image,PPMHeader* header);
int writePPMToFile(const char* filename,unsigned char *image,PPMHeader* header);
int readBMPToMem(const char* filename,unsigned char *&image,BMPHeader* header);
int writeBMPToFile(const char* filename,unsigned char *image,BMPHeader* header);
int readPPMToMem(const char* filename,unsigned char *&image,PPMHeader* header);
int writePPMToFile(const char* filename,unsigned char *image,PPMHeader* header);
int readTIFFToMem(const char* filename,unsigned char *&image,TIFFHeader* header);
int writeTIFFToFile(const char* filename,unsigned char *image,TIFFHeader* header);
int readGIFToMem(const char* filename,unsigned char *&image,GIFHeader* header);
int writeGIFToFile(const char* filename,unsigned char *image,GIFHeader* header);
#endif
unsigned int caculateImageSize(unsigned int width,unsigned int height,int format);
unsigned int getImageBitsPerPix(int format);
int writeMemToFile(const char* filename,int size,unsigned char *image);
int readFileToMem(const char* filename,int size,unsigned char *image);
int mapStringToFormat(string value);
string mapFormatToString(int value);
unsigned long getCurrentTime();
bool isNormalFormat(ImgFormat format);
bool isRGBFormat(ImgFormat format);
bool isYUVFormat(ImgFormat format);
bool isGRAYFormat(ImgFormat format);
bool isRAWFormat(ImgFormat format);
int getPixValueByFormat(unsigned char* src,unsigned int width,unsigned int height,PixValue& p_value,PixPos& p_pos,int format);
int setPixValueByFormat(unsigned char* src,unsigned int width,unsigned int height,PixValue& p_value,PixPos& p_pos,int format);
std::vector<ImgFormat> querySupportFormats();
int bayerBilinear(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile);
int bayerHQLinear(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile);
int bayerNearest(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile);
int bayerEdgeSense(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile);

#endif // IMAGEUTILS_H
