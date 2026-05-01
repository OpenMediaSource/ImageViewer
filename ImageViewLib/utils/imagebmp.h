#ifndef __IMAGE_BMP_H__
#define __IMAGE_BMP_H__
#include <stdint.h>

int BmpWrite(const char* path, uint32_t pixelW, uint32_t pixelH, uint32_t pixelS, uint8_t* data_p);
int BmpRead(const char* path, uint32_t& pixelW, uint32_t& pixelH, uint32_t& pixelS, uint8_t*& dataPtr);
#endif //__BMP_H__