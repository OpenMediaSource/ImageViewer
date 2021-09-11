#ifndef IMAGEUTILS_H
#define IMAGEUTILS_H
#include "imagehander.h"
#include "log.h"
#include <memory>

unsigned int caculateImageSize(unsigned int width,unsigned int height,int format);
unsigned int getImageBitsPerPix(int format);

#endif // IMAGEUTILS_H
