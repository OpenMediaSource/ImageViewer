#ifndef _IMAGE_TIFF_H_
#define _IMAGE_TIFF_H_

int TiffRead(const char* filename, int& width, int& height,
             int& channels, unsigned char*& image);
int TiffWrite(const char* filename, int width, int height,
              int channels, unsigned char* image);

#endif
