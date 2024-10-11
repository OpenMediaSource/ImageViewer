#ifndef __IMAGE_BMP_H__
#define __IMAGE_BMP_H__
#include <stdint.h>
typedef struct BMP_FILE_HEADER_t
{  
    uint32_t bfSize; 
    uint16_t bfReserved1; 
    uint16_t bfReserved2; 
    uint32_t bfOffBits;
}BMP_FILE_HEADER;//12 bytes
typedef struct BMP_INFO_HEADER_t
{
    uint32_t      biSize;
    int32_t       biWidth;
    int32_t       biHeight;
    uint16_t      biPlanes;
    uint16_t      biBitCount;
    uint32_t      biCompression;
    uint32_t      biSizeImage;
    int32_t       biXPelsPerMeter;
    int32_t       biYPelsPerMeter;
    uint32_t      biClrUsed;
    uint32_t      biClrImportant;
}BMP_INFO_HEADER;//40 bytes


int writeBmpDataToFile(uint8_t * data_p,uint32_t pixelW,uint32_t pixelH,uint32_t pixelS,const char * path,int compLevel);
int readBmpFromFile(const char* path,BMP_FILE_HEADER * bmpFileHeader_p,BMP_INFO_HEADER * bmpInfoHeader_p,uint8_t *& dataPtr);
#endif //__BMP_H__