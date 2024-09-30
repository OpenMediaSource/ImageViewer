#ifndef IMAGEUTILS_H
#define IMAGEUTILS_H

#include <iostream>
#include <memory>
#include <vector>
#include <stdlib.h>
#include <strings.h>
#include <unistd.h>
#include "imagestruct.h"
#include "imagetiff.h"
#include "imagebmp.h"
#include "imageppm.h"

using namespace std;
#if 0
typedef struct _PPMHeader
{
    PPM_INFO_HEADER ppmInfoHeader;
}PPMHeader;
typedef struct _BMPHeader
{
    BMP_FILE_HEADER bmpFileHeader;
    BMP_INFO_HEADER bmpInfoHeader;
}BMPHeader;
typedef struct _TIFFHeader
{
    IFH fileHeader;
    IFD infoHeader;
}TIFFHeader;
typedef struct _GIFHeader
{

}GIFHeader;
int readPPMToMem(const char* filename,unsigned char *image,PPMHeader* header);
int writePPMToFile(const char* filename,unsigned char *image,PPMHeader* header);
int readBMPToMem(const char* filename,unsigned char *image,BMPHeader* header);
int writeBMPToFile(const char* filename,unsigned char *image,BMPHeader* header);
int readPPMToMem(const char* filename,unsigned char *image,PPMHeader* header);
int writePPMToFile(const char* filename,unsigned char *image,PPMHeader* header);
int readTIFFToMem(const char* filename,unsigned char *image,TIFFHeader* header);
int writeTIFFToFile(const char* filename,unsigned char *image,TIFFHeader* header);
int readGIFToMem(const char* filename,unsigned char *image,GIFHeader* header);
int writeGIFToFile(const char* filename,unsigned char *image,GIFHeader* header);
#endif
unsigned int caculateImageSize(unsigned int width,unsigned int height,int format);
unsigned int getImageBitsPerPix(int format);
int readMemToFile(const char* filename,int size,unsigned char *image);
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
