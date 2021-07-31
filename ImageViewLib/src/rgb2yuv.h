#ifndef RGB2YUV_H
#define RGB2YUV_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include<algorithm>
using namespace std;


class RGB2YUV
{
public:
    RGB2YUV();
    int rgb24_to_yuv420 (int x_dim, int y_dim,
                         unsigned char *bmp,
                         unsigned char *yuv, int flip);
    void rgb24_to_yuv420p(uint8_t *lum, uint8_t *cb, uint8_t *cr,
                          uint8_t *src, int width, int height);
private:
    void init_lookup_table();

};

#endif // RGB2YUV_H
