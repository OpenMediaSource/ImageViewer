#ifndef IMAGE_PIXEL_H
#define IMAGE_PIXEL_H
#include <string>
#include <vector>
#include "imageformat.h"
namespace NsPixel
{
    using namespace std;
    typedef struct
    {
        char name[256];
        int format;
        float bytes_per_pix;
    }ImageDesc;


    typedef struct __PixValue {
        unsigned char x;
        unsigned char y;
        unsigned char z;
        unsigned char a;
    }PixValue;

    typedef struct __PixPos {
        unsigned int x;
        unsigned int y;
    }PixPos;

    int getPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height, PixValue& p_value, PixPos& p_pos, int format);
    int setPixValueByFormat(unsigned char* src, unsigned int width, unsigned int height, PixValue& p_value, PixPos& p_pos, int format);
}
#endif
