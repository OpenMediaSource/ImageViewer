#ifndef __IMAGE_BMP_H__
#define __IMAGE_BMP_H__
int BmpWrite(const char* path, int pixelW, int pixelH, int pixelS, unsigned char* data_p);
// int BmpRead(const char* path, int& pixelW, int& pixelH, int& pixelS, unsigned char*& dataPtr);
#endif //__BMP_H__