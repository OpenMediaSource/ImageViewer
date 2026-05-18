#ifndef __IMAGE_GIF_H__
#define __IMAGE_GIF_H__

int GifWrite(const char* path, int width, int height, int channels, unsigned char* data);
//int GifRead(const char* path, int& width, int& height, int& channels, unsigned char*& data);
#endif