
// ============================================================
// Public interface:
// ============================================================

#ifndef __IMAGE_JPEG_H__
#define __IMAGE_JPEG_H__

#include <stdint.h>
typedef struct _JPEG_INFO_HEADER
{
    int width;
    int height;
    int channels;
    int quality;//for write operation
}JPEG_INFO_HEADER;
// int JpegRead(const char* filename, unsigned char*& image, JPEG_INFO_HEADER* header);
int JpegWrite(const char* filename, unsigned char* image, JPEG_INFO_HEADER* header);
#endif
