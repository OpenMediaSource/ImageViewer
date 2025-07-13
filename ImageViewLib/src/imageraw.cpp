#include <map>
#include <vector>
#include <math.h>
#include <assert.h>
#include <malloc.h>
#include <string.h>

#include "log.h"
#include "imageutils.h"

#define CLIP(x, y) \
    do             \
    {              \
        if (x < y) \
            x = x; \
        else       \
            x = y; \
    } while (0);

static void ClearBorders(uint8_t *rgb, int sx, int sy, int w)
{
    int i, j;
    // black edges are added with a width w:
    i = 3 * sx * w - 1;
    j = 3 * sx * sy - 1;
    while (i >= 0)
    {
        rgb[i--] = 0;
        rgb[j--] = 0;
    }
    int low = sx * (w - 1) * 3 - 1 + w * 3;
    i = low + sx * (sy - w * 2 + 1) * 3;
    while (i > low)
    {
        j = 6 * w;
        while (j > 0)
        {
            rgb[i--] = 0;
            j--;
        }
        i -= (sx - 2 * w) * 3;
    }
}

int bayerBilinear(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile)
{
    assert(isRAWFormat(tile));
    const int bayerStep = sx;
    const int rgbStep = 3 * sx;
    int width = sx;
    int height = sy;
    /*
       the two letters  of the OpenCV name are respectively
       the 4th and 3rd letters from the blinky name,
       and we also have to switch R and B (OpenCV is BGR)

       CV_BayerBG2BGR <-> IMAGE_FORMAT_BGGR
       CV_BayerGB2BGR <-> IMAGE_FORMAT_GBRG
       CV_BayerGR2BGR <-> IMAGE_FORMAT_GRBG

       int blue = tile == CV_BayerBG2BGR || tile == CV_BayerGB2BGR ? -1 : 1;
       int start_with_green = tile == CV_BayerGB2BGR || tile == CV_BayerGR2BGR;
     */
    int blue = tile == IMAGE_FORMAT_RAW8_BGGR || tile == IMAGE_FORMAT_RAW8_GBRG ? -1 : 1;
    int start_with_green = tile == IMAGE_FORMAT_RAW8_GBRG || tile == IMAGE_FORMAT_RAW8_GRBG;

    ClearBorders(rgb, sx, sy, 1);
    rgb += rgbStep + 3 + 1;
    height -= 2;
    width -= 2;

    for (; height--; bayer += bayerStep, rgb += rgbStep)
    {
        int t0, t1;
        const uint8_t *bayerEnd = bayer + width;

        if (start_with_green)
        {
            /* OpenCV has a bug in the next line, which was
               t0 = (bayer[0] + bayer[bayerStep * 2] + 1) >> 1; */
            t0 = (bayer[1] + bayer[bayerStep * 2 + 1] + 1) >> 1;
            t1 = (bayer[bayerStep] + bayer[bayerStep + 2] + 1) >> 1;
            rgb[-blue] = (uint8_t)t0;
            rgb[0] = bayer[bayerStep + 1];
            rgb[blue] = (uint8_t)t1;
            bayer++;
            rgb += 3;
        }

        if (blue > 0)
        {
            for (; bayer <= bayerEnd - 2; bayer += 2, rgb += 6)
            {
                t0 = (bayer[0] + bayer[2] + bayer[bayerStep * 2] +
                      bayer[bayerStep * 2 + 2] + 2) >>
                     2;
                t1 = (bayer[1] + bayer[bayerStep] +
                      bayer[bayerStep + 2] + bayer[bayerStep * 2 + 1] +
                      2) >>
                     2;
                rgb[-1] = (uint8_t)t0;
                rgb[0] = (uint8_t)t1;
                rgb[1] = bayer[bayerStep + 1];

                t0 = (bayer[2] + bayer[bayerStep * 2 + 2] + 1) >> 1;
                t1 = (bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                      1) >>
                     1;
                rgb[2] = (uint8_t)t0;
                rgb[3] = bayer[bayerStep + 2];
                rgb[4] = (uint8_t)t1;
            }
        }
        else
        {
            for (; bayer <= bayerEnd - 2; bayer += 2, rgb += 6)
            {
                t0 = (bayer[0] + bayer[2] + bayer[bayerStep * 2] +
                      bayer[bayerStep * 2 + 2] + 2) >>
                     2;
                t1 = (bayer[1] + bayer[bayerStep] +
                      bayer[bayerStep + 2] + bayer[bayerStep * 2 + 1] +
                      2) >>
                     2;
                rgb[1] = (uint8_t)t0;
                rgb[0] = (uint8_t)t1;
                rgb[-1] = bayer[bayerStep + 1];

                t0 = (bayer[2] + bayer[bayerStep * 2 + 2] + 1) >> 1;
                t1 = (bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                      1) >>
                     1;
                rgb[4] = (uint8_t)t0;
                rgb[3] = bayer[bayerStep + 2];
                rgb[2] = (uint8_t)t1;
            }
        }

        if (bayer < bayerEnd)
        {
            t0 = (bayer[0] + bayer[2] + bayer[bayerStep * 2] +
                  bayer[bayerStep * 2 + 2] + 2) >>
                 2;
            t1 = (bayer[1] + bayer[bayerStep] +
                  bayer[bayerStep + 2] + bayer[bayerStep * 2 + 1] +
                  2) >>
                 2;
            rgb[-blue] = (uint8_t)t0;
            rgb[0] = (uint8_t)t1;
            rgb[blue] = bayer[bayerStep + 1];
            bayer++;
            rgb += 3;
        }

        bayer -= width;
        rgb -= width * 3;

        blue = -blue;
        start_with_green = !start_with_green;
    }
    return 0;
}
int bayerNearest(const uint8_t *bayer, uint8_t *rgb888, int width, int height, int tile)
{
    int i, j;
    int bayerlineWidth = width;
    int rgblineWidth = width * 3;
    int rgbSize = width * height * 3;
    int isStartGreen = (tile == IMAGE_FORMAT_RAW8_GBRG || tile == IMAGE_FORMAT_RAW8_GRBG) ? 1 : 0;
    int isRedFirst = (tile == IMAGE_FORMAT_RAW8_RGGB || tile == IMAGE_FORMAT_RAW8_GRBG) ? 1 : 0;
    // add black border

    // left
    for (i = (rgblineWidth - 3); i < rgbSize; i += (rgblineWidth - 3))
    {
        rgb888[i++] = 0;
        rgb888[i++] = 0;
        rgb888[i++] = 0;
    }

    // bottom
    memset(rgb888 + (height - 1) * rgblineWidth, 8, rgbSize - (height - 1) * rgblineWidth);

    for (; height--;)
    {
        if (isStartGreen)
        {
            if (isRedFirst)
            {
                rgb888[0] = bayer[1];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[width];
            }
            else
            {
                rgb888[0] = bayer[width];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[1];
            }
            rgb888 += 3;
            bayer++;
        }

        for (i = 0; i <= width - 2 - isStartGreen; i += 2)
        {
            if (isRedFirst)
            {
                rgb888[0] = bayer[0];
                rgb888[1] = bayer[width];
                rgb888[2] = bayer[width + 1];
                rgb888 += 3;
                bayer++;

                rgb888[0] = bayer[1];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[width];
                rgb888 += 3;
                bayer++;
            }
            else
            {
                rgb888[0] = bayer[width + 1];
                rgb888[1] = bayer[width];
                rgb888[2] = bayer[0];
                rgb888 += 3;
                bayer++;

                rgb888[0] = bayer[width];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[1];
                rgb888 += 3;
                bayer++;
            }
        }

        if (i < width)
        {
            if (isRedFirst)
            {
                rgb888[0] = bayer[0];
                rgb888[1] = bayer[width];
                rgb888[2] = bayer[-1];
            }
            else
            {
                rgb888[0] = bayer[width];
                rgb888[1] = bayer[0];
                rgb888[2] = bayer[-1];
            }
            rgb888 += 3;
            bayer++;
        }
        isStartGreen = !isStartGreen;
        isRedFirst = !isRedFirst;
    }

    return 0;
}
int bayerHQLinear(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile)
{
    const int bayerStep = sx;
    const int rgbStep = 3 * sx;
    int width = sx;
    int height = sy;
    int blue = tile == IMAGE_FORMAT_RAW8_BGGR || tile == IMAGE_FORMAT_RAW8_GBRG ? -1 : 1;
    int start_with_green = tile == IMAGE_FORMAT_RAW8_GBRG || tile == IMAGE_FORMAT_RAW8_GRBG;

    ClearBorders(rgb, sx, sy, 2);
    rgb += 2 * rgbStep + 6 + 1;
    height -= 4;
    width -= 4;

    /* We begin with a (+1 line,+1 column) offset with respect to bilinear decoding, so start_with_green is the same, but blue is opposite */
    blue = -blue;

    for (; height--; bayer += bayerStep, rgb += rgbStep)
    {
        int t0, t1;
        const uint8_t *bayerEnd = bayer + width;
        const int bayerStep2 = bayerStep * 2;
        const int bayerStep3 = bayerStep * 3;
        const int bayerStep4 = bayerStep * 4;

        if (start_with_green)
        {
            /* at green pixel */
            rgb[0] = bayer[bayerStep2 + 2];
            t0 = rgb[0] * 5 + ((bayer[bayerStep + 2] + bayer[bayerStep3 + 2]) << 2) - bayer[2] - bayer[bayerStep + 1] - bayer[bayerStep + 3] - bayer[bayerStep3 + 1] - bayer[bayerStep3 + 3] - bayer[bayerStep4 + 2] + ((bayer[bayerStep2] + bayer[bayerStep2 + 4] + 1) >> 1);
            t1 = rgb[0] * 5 +
                 ((bayer[bayerStep2 + 1] + bayer[bayerStep2 + 3]) << 2) - bayer[bayerStep2] - bayer[bayerStep + 1] - bayer[bayerStep + 3] - bayer[bayerStep3 + 1] - bayer[bayerStep3 + 3] - bayer[bayerStep2 + 4] + ((bayer[2] + bayer[bayerStep4 + 2] + 1) >> 1);
            t0 = (t0 + 4) >> 3;
            CLIP(t0, rgb[-blue]);
            t1 = (t1 + 4) >> 3;
            CLIP(t1, rgb[blue]);
            bayer++;
            rgb += 3;
        }

        if (blue > 0)
        {
            for (; bayer <= bayerEnd - 2; bayer += 2, rgb += 6)
            {
                /* B at B */
                rgb[1] = bayer[bayerStep2 + 2];
                /* R at B */
                t0 = ((bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                       bayer[bayerStep3 + 1] + bayer[bayerStep3 + 3])
                      << 1) -
                     (((bayer[2] + bayer[bayerStep2] +
                        bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) *
                           3 +
                       1) >>
                      1) +
                     rgb[1] * 6;
                /* G at B */
                t1 = ((bayer[bayerStep + 2] + bayer[bayerStep2 + 1] +
                       bayer[bayerStep2 + 3] + bayer[bayerStep3 + 2])
                      << 1) -
                     (bayer[2] + bayer[bayerStep2] +
                      bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) +
                     (rgb[1] << 2);
                t0 = (t0 + 4) >> 3;
                CLIP(t0, rgb[-1]);
                t1 = (t1 + 4) >> 3;
                CLIP(t1, rgb[0]);
                /* at green pixel */
                rgb[3] = bayer[bayerStep2 + 3];
                t0 = rgb[3] * 5 + ((bayer[bayerStep + 3] + bayer[bayerStep3 + 3]) << 2) - bayer[3] - bayer[bayerStep + 2] - bayer[bayerStep + 4] - bayer[bayerStep3 + 2] - bayer[bayerStep3 + 4] - bayer[bayerStep4 + 3] +
                     ((bayer[bayerStep2 + 1] + bayer[bayerStep2 + 5] +
                       1) >>
                      1);
                t1 = rgb[3] * 5 +
                     ((bayer[bayerStep2 + 2] + bayer[bayerStep2 + 4]) << 2) - bayer[bayerStep2 + 1] - bayer[bayerStep + 2] - bayer[bayerStep + 4] - bayer[bayerStep3 + 2] - bayer[bayerStep3 + 4] - bayer[bayerStep2 + 5] + ((bayer[3] + bayer[bayerStep4 + 3] + 1) >> 1);
                t0 = (t0 + 4) >> 3;
                CLIP(t0, rgb[2]);
                t1 = (t1 + 4) >> 3;
                CLIP(t1, rgb[4]);
            }
        }
        else
        {
            for (; bayer <= bayerEnd - 2; bayer += 2, rgb += 6)
            {
                /* R at R */
                rgb[-1] = bayer[bayerStep2 + 2];
                /* B at R */
                t0 = ((bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                       bayer[bayerStep3 + 1] + bayer[bayerStep3 + 3])
                      << 1) -
                     (((bayer[2] + bayer[bayerStep2] +
                        bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) *
                           3 +
                       1) >>
                      1) +
                     rgb[-1] * 6;
                /* G at R */
                t1 = ((bayer[bayerStep + 2] + bayer[bayerStep2 + 1] +
                       bayer[bayerStep2 + 3] + bayer[bayerStep * 3 + 2])
                      << 1) -
                     (bayer[2] + bayer[bayerStep2] +
                      bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) +
                     (rgb[-1] << 2);
                t0 = (t0 + 4) >> 3;
                CLIP(t0, rgb[1]);
                t1 = (t1 + 4) >> 3;
                CLIP(t1, rgb[0]);

                /* at green pixel */
                rgb[3] = bayer[bayerStep2 + 3];
                t0 = rgb[3] * 5 + ((bayer[bayerStep + 3] + bayer[bayerStep3 + 3]) << 2) - bayer[3] - bayer[bayerStep + 2] - bayer[bayerStep + 4] - bayer[bayerStep3 + 2] - bayer[bayerStep3 + 4] - bayer[bayerStep4 + 3] +
                     ((bayer[bayerStep2 + 1] + bayer[bayerStep2 + 5] +
                       1) >>
                      1);
                t1 = rgb[3] * 5 +
                     ((bayer[bayerStep2 + 2] + bayer[bayerStep2 + 4]) << 2) - bayer[bayerStep2 + 1] - bayer[bayerStep + 2] - bayer[bayerStep + 4] - bayer[bayerStep3 + 2] - bayer[bayerStep3 + 4] - bayer[bayerStep2 + 5] + ((bayer[3] + bayer[bayerStep4 + 3] + 1) >> 1);
                t0 = (t0 + 4) >> 3;
                CLIP(t0, rgb[4]);
                t1 = (t1 + 4) >> 3;
                CLIP(t1, rgb[2]);
            }
        }

        if (bayer < bayerEnd)
        {
            /* B at B */
            rgb[blue] = bayer[bayerStep2 + 2];
            /* R at B */
            t0 = ((bayer[bayerStep + 1] + bayer[bayerStep + 3] +
                   bayer[bayerStep3 + 1] + bayer[bayerStep3 + 3])
                  << 1) -
                 (((bayer[2] + bayer[bayerStep2] +
                    bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) *
                       3 +
                   1) >>
                  1) +
                 rgb[blue] * 6;
            /* G at B */
            t1 = (((bayer[bayerStep + 2] + bayer[bayerStep2 + 1] +
                    bayer[bayerStep2 + 3] + bayer[bayerStep3 + 2]))
                  << 1) -
                 (bayer[2] + bayer[bayerStep2] +
                  bayer[bayerStep2 + 4] + bayer[bayerStep4 + 2]) +
                 (rgb[blue] << 2);
            t0 = (t0 + 4) >> 3;
            CLIP(t0, rgb[-blue]);
            t1 = (t1 + 4) >> 3;
            CLIP(t1, rgb[0]);
            bayer++;
            rgb += 3;
        }

        bayer -= width;
        rgb -= width * 3;

        blue = -blue;
        start_with_green = !start_with_green;
    }

    return 0;
}
int bayerEdgeSense(const uint8_t *bayer, uint8_t *rgb, int sx, int sy, int tile)
{
    uint8_t *outR, *outG, *outB;
    int i3, j3, base;
    int i, j;
    int dh, dv;
    int tmp;
    int sx3 = sx * 3;

    // sx and sy should be even
    switch (tile)
    {
    case IMAGE_FORMAT_RAW8_GRBG:
    case IMAGE_FORMAT_RAW8_BGGR:
        outR = &rgb[0];
        outG = &rgb[1];
        outB = &rgb[2];
        break;
    case IMAGE_FORMAT_RAW8_GBRG:
    case IMAGE_FORMAT_RAW8_RGGB:
        outR = &rgb[2];
        outG = &rgb[1];
        outB = &rgb[0];
        break;
    default:
        return -1;
    }

    switch (tile)
    {
    case IMAGE_FORMAT_RAW8_GRBG: //---------------------------------------------------------
    case IMAGE_FORMAT_RAW8_GBRG:
        // copy original RGB data to output images
        for (i = 0, i3 = 0; i < sy * sx; i += (sx << 1), i3 += (sx3 << 1))
        {
            for (j = 0, j3 = 0; j < sx; j += 2, j3 += 6)
            {
                base = i3 + j3;
                outG[base] = bayer[i + j];
                outG[base + sx3 + 3] = bayer[i + j + sx + 1];
                outR[base + 3] = bayer[i + j + 1];
                outB[base + sx3] = bayer[i + j + sx];
            }
        }
        // process GREEN channel
        for (i3 = 3 * sx3; i3 < (sy - 2) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 6; j3 < sx3 - 9; j3 += 6)
            {
                base = i3 + j3;
                dh = abs(((outB[base - 6] +
                           outB[base + 6]) >>
                          1) -
                         outB[base]);
                dv = abs(((outB[base - (sx3 << 1)] +
                           outB[base + (sx3 << 1)]) >>
                          1) -
                         outB[base]);
                tmp = (((outG[base - 3] + outG[base + 3]) >> 1) * (dh <= dv) +
                       ((outG[base - sx3] + outG[base + sx3]) >> 1) * (dh > dv));
                // tmp = (dh==dv) ? tmp>>1 : tmp;
                CLIP(tmp, outG[base]);
            }
        }

        for (i3 = 2 * sx3; i3 < (sy - 3) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 9; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                dh = abs(((outR[base - 6] +
                           outR[base + 6]) >>
                          1) -
                         outR[base]);
                dv = abs(((outR[base - (sx3 << 1)] +
                           outR[base + (sx3 << 1)]) >>
                          1) -
                         outR[base]);
                tmp = (((outG[base - 3] + outG[base + 3]) >> 1) * (dh <= dv) +
                       ((outG[base - sx3] + outG[base + sx3]) >> 1) * (dh > dv));
                // tmp = (dh==dv) ? tmp>>1 : tmp;
                CLIP(tmp, outG[base]);
            }
        }
        // process RED channel
        for (i3 = 0; i3 < (sy - 1) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 6; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - 3] -
                        outG[base - 3] +
                        outR[base + 3] -
                        outG[base + 3]) >>
                       1);
                CLIP(tmp, outR[base]);
            }
        }
        for (i3 = sx3; i3 < (sy - 2) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 3; j3 < sx3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - sx3] -
                        outG[base - sx3] +
                        outR[base + sx3] -
                        outG[base + sx3]) >>
                       1);
                CLIP(tmp, outR[base]);
            }
            for (j3 = 6; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - sx3 - 3] -
                        outG[base - sx3 - 3] +
                        outR[base - sx3 + 3] -
                        outG[base - sx3 + 3] +
                        outR[base + sx3 - 3] -
                        outG[base + sx3 - 3] +
                        outR[base + sx3 + 3] -
                        outG[base + sx3 + 3]) >>
                       2);
                CLIP(tmp, outR[base]);
            }
        }

        // process BLUE channel
        for (i3 = sx3; i3 < sy * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 3; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - 3] -
                        outG[base - 3] +
                        outB[base + 3] -
                        outG[base + 3]) >>
                       1);
                CLIP(tmp, outB[base]);
            }
        }
        for (i3 = 2 * sx3; i3 < (sy - 1) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 0; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - sx3] -
                        outG[base - sx3] +
                        outB[base + sx3] -
                        outG[base + sx3]) >>
                       1);
                CLIP(tmp, outB[base]);
            }
            for (j3 = 3; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - sx3 - 3] -
                        outG[base - sx3 - 3] +
                        outB[base - sx3 + 3] -
                        outG[base - sx3 + 3] +
                        outB[base + sx3 - 3] -
                        outG[base + sx3 - 3] +
                        outB[base + sx3 + 3] -
                        outG[base + sx3 + 3]) >>
                       2);
                CLIP(tmp, outB[base]);
            }
        }
        break;

    case IMAGE_FORMAT_RAW8_BGGR: //---------------------------------------------------------
    case IMAGE_FORMAT_RAW8_RGGB:
        // copy original RGB data to output images
        for (i = 0, i3 = 0; i < sy * sx; i += (sx << 1), i3 += (sx3 << 1))
        {
            for (j = 0, j3 = 0; j < sx; j += 2, j3 += 6)
            {
                base = i3 + j3;
                outB[base] = bayer[i + j];
                outR[base + sx3 + 3] = bayer[i + sx + (j + 1)];
                outG[base + 3] = bayer[i + j + 1];
                outG[base + sx3] = bayer[i + sx + j];
            }
        }
        // process GREEN channel
        for (i3 = 2 * sx3; i3 < (sy - 2) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 6; j3 < sx3 - 9; j3 += 6)
            {
                base = i3 + j3;
                dh = abs(((outB[base - 6] +
                           outB[base + 6]) >>
                          1) -
                         outB[base]);
                dv = abs(((outB[base - (sx3 << 1)] +
                           outB[base + (sx3 << 1)]) >>
                          1) -
                         outB[base]);
                tmp = (((outG[base - 3] + outG[base + 3]) >> 1) * (dh <= dv) +
                       ((outG[base - sx3] + outG[base + sx3]) >> 1) * (dh > dv));
                // tmp = (dh==dv) ? tmp>>1 : tmp;
                CLIP(tmp, outG[base]);
            }
        }
        for (i3 = 3 * sx3; i3 < (sy - 3) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 9; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                dh = abs(((outR[base - 6] +
                           outR[base + 6]) >>
                          1) -
                         outR[base]);
                dv = abs(((outR[base - (sx3 << 1)] +
                           outR[base + (sx3 << 1)]) >>
                          1) -
                         outR[base]);
                tmp = (((outG[base - 3] + outG[base + 3]) >> 1) * (dh <= dv) +
                       ((outG[base - sx3] + outG[base + sx3]) >> 1) * (dh > dv));
                // tmp = (dh==dv) ? tmp>>1 : tmp;
                CLIP(tmp, outG[base]);
            }
        }
        // process RED channel
        for (i3 = sx3; i3 < (sy - 1) * sx3; i3 += (sx3 << 1))
        { // G-points (1/2)
            for (j3 = 6; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - 3] -
                        outG[base - 3] +
                        outR[base + 3] -
                        outG[base + 3]) >>
                       1);
                CLIP(tmp, outR[base]);
            }
        }
        for (i3 = 2 * sx3; i3 < (sy - 2) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 3; j3 < sx3; j3 += 6)
            { // G-points (2/2)
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - sx3] -
                        outG[base - sx3] +
                        outR[base + sx3] -
                        outG[base + sx3]) >>
                       1);
                CLIP(tmp, outR[base]);
            }
            for (j3 = 6; j3 < sx3 - 3; j3 += 6)
            { // B-points
                base = i3 + j3;
                tmp = outG[base] +
                      ((outR[base - sx3 - 3] -
                        outG[base - sx3 - 3] +
                        outR[base - sx3 + 3] -
                        outG[base - sx3 + 3] +
                        outR[base + sx3 - 3] -
                        outG[base + sx3 - 3] +
                        outR[base + sx3 + 3] -
                        outG[base + sx3 + 3]) >>
                       2);
                CLIP(tmp, outR[base]);
            }
        }

        // process BLUE channel
        for (i = 0, i3 = 0; i < sy * sx; i += (sx << 1), i3 += (sx3 << 1))
        {
            for (j = 1, j3 = 3; j < sx - 2; j += 2, j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - 3] -
                        outG[base - 3] +
                        outB[base + 3] -
                        outG[base + 3]) >>
                       1);
                CLIP(tmp, outB[base]);
            }
        }
        for (i3 = sx3; i3 < (sy - 1) * sx3; i3 += (sx3 << 1))
        {
            for (j3 = 0; j3 < sx3 - 3; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - sx3] -
                        outG[base - sx3] +
                        outB[base + sx3] -
                        outG[base + sx3]) >>
                       1);
                CLIP(tmp, outB[base]);
            }
            for (j3 = 3; j3 < sx3 - 6; j3 += 6)
            {
                base = i3 + j3;
                tmp = outG[base] +
                      ((outB[base - sx3 - 3] -
                        outG[base - sx3 - 3] +
                        outB[base - sx3 + 3] -
                        outG[base - sx3 + 3] +
                        outB[base + sx3 - 3] -
                        outG[base + sx3 - 3] +
                        outB[base + sx3 + 3] -
                        outG[base + sx3 + 3]) >>
                       2);
                CLIP(tmp, outB[base]);
            }
        }
        break;
    }

    ClearBorders(rgb, sx, sy, 3);

    return 0;
}
int getRAWValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int raw_format)
{
    LOG_CHECK_COND_RETURN(src == nullptr, -1, "src is nullptr");
    if (isRAWFormat((ImgFormat)raw_format) == false)
    {
        LOGE("only support YUV formats to get");
        return -1;
    }
    switch (raw_format)
    {
    case IMAGE_FORMAT_RAW8_RGGB:
        /* code */
        break;
    case IMAGE_FORMAT_RAW8_GRBG:
        /* code */
        break;
    case IMAGE_FORMAT_RAW8_BGGR:
        /* code */
        break;
    case IMAGE_FORMAT_RAW8_GBRG:
        /* code */
        break;
    default:
        break;
    }
#if 0
    if(raw_format==IMAGE_FORMAT_RAW8_RGGB)
    {
        if(p_pos.x==0)
        {
            if(p_pos.y==0)
            {
                p_value.a=255;

                unsigned int rggb_r0=*src;
                unsigned int rggb_g0=*(src+1);
                unsigned int rggb_g1=*(src+width);
                unsigned int rggb_b0=*(src+width+1);
                p_value.x=rggb_r0;
                p_value.y=(rggb_g0+rggb_g1)/2;
                p_value.z=rggb_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int rggb_r0=*(src+(p_pos.y-1)*width);
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+1);
                unsigned int rggb_g1=*(src+p_pos.y*width);
                unsigned int rggb_b0=*(src+p_pos.y*width+1);
                p_value.x=rggb_r0;
                p_value.y=(rggb_g0+rggb_g1)/2;
                p_value.z=rggb_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int rggb_g1=*(src+p_pos.y*width);
                    unsigned int rggb_r0=*(src+(p_pos.y-1)*width);
                    unsigned int rggb_r1=*(src+(p_pos.y+1)*width);
                    unsigned int rggb_b0=*(src+p_pos.y*width+1);
                    unsigned int rggb_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int rggb_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(rggb_r1+rggb_r0)/2;
                    p_value.y=(rggb_g1+rggb_g2+rggb_g0)/3;
                    p_value.z=rggb_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int rggb_r0=*(src+p_pos.y*width);
                    unsigned int rggb_g0=*(src+(p_pos.y-1)*width);
                    unsigned int rggb_g2=*(src+(p_pos.y+1)*width);
                    unsigned int rggb_g1=*(src+p_pos.y*width+1);
                    unsigned int rggb_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int rggb_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=rggb_r0;
                    p_value.y=(rggb_g1+rggb_g2+rggb_g0)/3;
                    p_value.z=(rggb_b1+rggb_b0)/2;
                }

            }

        }
        else if(p_pos.x==(width-1))
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int rggb_r0=*(src+p_pos.x-1);
                unsigned int rggb_g0=*(src+p_pos.x);
                unsigned int rggb_g1=*(src+(p_pos.x+1)*width-1);
                unsigned int rggb_b0=*(src+p_pos.x+width);
                p_value.x=rggb_r0;
                p_value.y=(rggb_g1+rggb_g0)/2;
                p_value.z=rggb_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int rggb_r0=*(src+(p_pos.y-1)*width-1);
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width);
                unsigned int rggb_g1=*(src+p_pos.y*width-1);
                unsigned int rggb_b0=*(src+p_pos.y*width);
                p_value.x=rggb_r0;
                p_value.y=(rggb_g1+rggb_g0)/2;
                p_value.z=rggb_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int rggb_g1=*(src+p_pos.y*width);
                    unsigned int rggb_r0=*(src+(p_pos.y-1)*width);
                    unsigned int rggb_r1=*(src+(p_pos.y+1)*width);
                    unsigned int rggb_b0=*(src+p_pos.y*width+1);
                    unsigned int rggb_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int rggb_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(rggb_r1+rggb_r0)/2;
                    p_value.y=(rggb_g1+rggb_g2+rggb_g0)/3;
                    p_value.z=rggb_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int rggb_r0=*(src+p_pos.y*width);
                    unsigned int rggb_g0=*(src+(p_pos.y-1)*width);
                    unsigned int rggb_g2=*(src+(p_pos.y+1)*width);
                    unsigned int rggb_g1=*(src+p_pos.y*width+1);
                    unsigned int rggb_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int rggb_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=rggb_r0;
                    p_value.y=(rggb_g1+rggb_g2+rggb_g0)/3;
                    p_value.z=(rggb_b1+rggb_b0)/2;
                }

            }
        }
        else
        {
            if((p_pos.x%2==0)&&(p_pos.y%2==0))
            {
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int rggb_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int rggb_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int rggb_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int rggb_b0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int rggb_b1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int rggb_b2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int rggb_b3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int rggb_r0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x =  rggb_r0;
                p_value.y = (rggb_g1 + rggb_g2 + rggb_g3 + rggb_g0) / 4;
                p_value.z = (rggb_b1 + rggb_b2 + rggb_b3 + rggb_b0) / 4;
            }
            else if((p_pos.x%2==0)&&(p_pos.y%2==1))
            {
                unsigned int rggb_r0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int rggb_r1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int rggb_b0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int rggb_b1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int rggb_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int rggb_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int rggb_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int rggb_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (rggb_r1+rggb_r0)/2;
                p_value.y = (rggb_g0+rggb_g1 + rggb_g2 + rggb_g3 + rggb_g4) / 5;
                p_value.z = (rggb_b1 + rggb_b0 ) / 2;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==0))
            {
                unsigned int rggb_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int rggb_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int rggb_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int rggb_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int rggb_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int rggb_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int rggb_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int rggb_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (rggb_r1+rggb_r0)/2;
                p_value.y = (rggb_g0+rggb_g1 + rggb_g2 + rggb_g3 + rggb_g4) / 5;
                p_value.z = (rggb_b1 + rggb_b0 ) / 2;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==1))
            {
                unsigned int rggb_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int rggb_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int rggb_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int rggb_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int rggb_r0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int rggb_r1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int rggb_r2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int rggb_r3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int rggb_b0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (rggb_r1 + rggb_r2 + rggb_r3 + rggb_r0) / 4;
                p_value.y = (rggb_g1 + rggb_g2 + rggb_g3 + rggb_g0) / 4;
                p_value.z = rggb_b0;
            }
        }
    }
    else if(raw_format==IMAGE_FORMAT_RAW8_GRBG)
    {
        if(p_pos.x==0)
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int grbg_g0=*src;
                unsigned int grbg_r0=*(src+1);
                unsigned int grbg_b0=*(src+width);
                unsigned int grbg_g1=*(src+width+1);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g0+grbg_g1)/2;
                p_value.z=grbg_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width+1);
                unsigned int grbg_b0=*(src+p_pos.y*width);
                unsigned int grbg_g1=*(src+p_pos.y*width+1);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g0+grbg_g1)/2;
                p_value.z=grbg_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int grbg_r0=*(src+p_pos.y*width);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_g1=*(src+p_pos.y*width+1);
                    unsigned int grbg_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=grbg_r0;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=(grbg_b1+grbg_b0)/2;
                }
                else{
                    p_value.a=255;
                    unsigned int grbg_g1=*(src+p_pos.y*width);
                    unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_r1=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_b0=*(src+p_pos.y*width+1);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(grbg_r1+grbg_r0)/2;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=grbg_b0;
                }

            }

        }
        else if(p_pos.x==(width-1))
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+p_pos.x-1);
                unsigned int grbg_r0=*(src+p_pos.x);
                unsigned int grbg_b0=*(src+(p_pos.x+width-1));
                unsigned int grbg_g1=*(src+p_pos.x+width);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g1+grbg_g0)/2;
                p_value.z=grbg_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width-1);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                unsigned int grbg_b0=*(src+p_pos.y*width-1);
                unsigned int grbg_g1=*(src+p_pos.y*width);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g1+grbg_g0)/2;
                p_value.z=grbg_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int grbg_r0=*(src+p_pos.y*width);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_g1=*(src+p_pos.y*width+1);
                    unsigned int grbg_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=grbg_r0;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=(grbg_b1+grbg_b0)/2;

                }
                else{
                    p_value.a=255;
                    unsigned int grbg_g1=*(src+p_pos.y*width);
                    unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_r1=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_b0=*(src+p_pos.y*width+1);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(grbg_r1+grbg_r0)/2;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=grbg_b0;
                }

            }
        }
        else
        {
            if((p_pos.x%2==0)&&(p_pos.y%2==0))
            {

                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1+grbg_r0)/2;
                p_value.y = (grbg_g0+grbg_g1 + grbg_g2 + grbg_g3 + grbg_g4) / 5;
                p_value.z = (grbg_b1 + grbg_b0 ) / 2;

            }
            else if((p_pos.x%2==0)&&(p_pos.y%2==1))
            {
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_r2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_r3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_b0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1 + grbg_r2 + grbg_r3 + grbg_r0) / 4;
                p_value.y = (grbg_g1 + grbg_g2 + grbg_g3 + grbg_g0) / 4;
                p_value.z = grbg_b0;

            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==0))
            {
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_b1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_b2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_b3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_r0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x =  grbg_r0;
                p_value.y = (grbg_g1 + grbg_g2 + grbg_g3 + grbg_g0) / 4;
                p_value.z = (grbg_b1 + grbg_b2 + grbg_b3 + grbg_b0) / 4;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==1))
            {
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_r1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_b0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_b1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1+grbg_r0)/2;
                p_value.y = (grbg_g0+grbg_g1 + grbg_g2 + grbg_g3 + grbg_g4) / 5;
                p_value.z = (grbg_b1 + grbg_b0 ) / 2;
            }
        }
    }
    else if(raw_format==IMAGE_FORMAT_RAW8_BGGR)
    {
     if(p_pos.x==0)
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int bggr_b0=*src;
                unsigned int bggr_g0=*(src+1);
                unsigned int bggr_g1=*(src+width);
                unsigned int bggr_r0=*(src+width+1);
                p_value.x=bggr_r0;
                p_value.y=(bggr_g0+bggr_g1)/2;
                p_value.z=bggr_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int bggr_b0=*(src+(p_pos.y-1)*width);
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+1);
                unsigned int bggr_g1=*(src+p_pos.y*width);
                unsigned int bggr_r0=*(src+p_pos.y*width+1);
                p_value.x=bggr_r0;
                p_value.y=(bggr_g0+bggr_g1)/2;
                p_value.z=bggr_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int bggr_r0=*(src+p_pos.y*width);
                    unsigned int bggr_g0=*(src+(p_pos.y-1)*width);
                    unsigned int bggr_g2=*(src+(p_pos.y+1)*width);
                    unsigned int bggr_g1=*(src+p_pos.y*width+1);
                    unsigned int bggr_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int bggr_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=bggr_r0;
                    p_value.y=(bggr_g1+bggr_g2+bggr_g0)/3;
                    p_value.z=(bggr_b1+bggr_b0)/2;

                }
                else{
                    p_value.a=255;
                    unsigned int bggr_g1=*(src+p_pos.y*width);
                    unsigned int bggr_b0=*(src+(p_pos.y-1)*width);
                    unsigned int bggr_b1=*(src+(p_pos.y+1)*width);
                    unsigned int bggr_r0=*(src+p_pos.y*width+1);
                    unsigned int bggr_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int bggr_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=bggr_r0;
                    p_value.y=(bggr_g1+bggr_g2+bggr_g0)/3;
                    p_value.z=bggr_b0;
                }

            }

        }
        else if(p_pos.x==(width-1))
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int bggr_r0=*(src+p_pos.x-1);
                unsigned int bggr_g0=*(src+p_pos.x);
                unsigned int bggr_g1=*(src+(p_pos.x+1)*width-1);
                unsigned int bggr_b0=*(src+p_pos.x+width);
                p_value.x=bggr_r0;
                p_value.y=(bggr_g1+bggr_g0)/2;
                p_value.z=bggr_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int bggr_b0=*(src+(p_pos.y-1)*width-1);
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width);
                unsigned int bggr_g1=*(src+p_pos.y*width-1);
                unsigned int bggr_r0=*(src+p_pos.y*width);
                p_value.x=bggr_r0;
                p_value.y=(bggr_g1+bggr_g0)/2;
                p_value.z=bggr_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int bggr_g1=*(src+p_pos.y*width);
                    unsigned int bggr_r0=*(src+(p_pos.y-1)*width);
                    unsigned int bggr_r1=*(src+(p_pos.y+1)*width);
                    unsigned int bggr_b0=*(src+p_pos.y*width+1);
                    unsigned int bggr_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int bggr_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(bggr_r1+bggr_r0)/2;
                    p_value.y=(bggr_g1+bggr_g2+bggr_g0)/3;
                    p_value.z=bggr_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int bggr_r0=*(src+p_pos.y*width);
                    unsigned int bggr_g0=*(src+(p_pos.y-1)*width);
                    unsigned int bggr_g2=*(src+(p_pos.y+1)*width);
                    unsigned int bggr_g1=*(src+p_pos.y*width+1);
                    unsigned int bggr_b0=*(src+(p_pos.y-1)*width+1);
                    unsigned int bggr_b1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=bggr_r0;
                    p_value.y=(bggr_g1+bggr_g2+bggr_g0)/3;
                    p_value.z=(bggr_b1+bggr_b0)/2;
                }

            }
        }
        else
        {
            if((p_pos.x%2==0)&&(p_pos.y%2==0))
            {
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int bggr_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int bggr_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int bggr_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int bggr_r0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int bggr_r1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int bggr_r2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int bggr_r3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int bggr_b0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (bggr_r1 + bggr_r2 + bggr_r3 + bggr_r0) / 4;
                p_value.y = (bggr_g1 + bggr_g2 + bggr_g3 + bggr_g0) / 4;
                p_value.z = bggr_b0;
            }
            else if((p_pos.x%2==0)&&(p_pos.y%2==1))
            {
                unsigned int bggr_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int bggr_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int bggr_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int bggr_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int bggr_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int bggr_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int bggr_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int bggr_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (bggr_r1+bggr_r0)/2;
                p_value.y = (bggr_g0+bggr_g1 + bggr_g2 + bggr_g3 + bggr_g4) / 5;
                p_value.z = (bggr_b1 + bggr_b0 ) / 2;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==0))
            {
                unsigned int bggr_r0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int bggr_r1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int bggr_b0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int bggr_b1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int bggr_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int bggr_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int bggr_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int bggr_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (bggr_r1+bggr_r0)/2;
                p_value.y = (bggr_g0+bggr_g1 + bggr_g2 + bggr_g3 + bggr_g4) / 5;
                p_value.z = (bggr_b1 + bggr_b0 ) / 2;

            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==1))
            {

                unsigned int bggr_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int bggr_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int bggr_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int bggr_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int bggr_b0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int bggr_b1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int bggr_b2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int bggr_b3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int bggr_r0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x =  bggr_r0;
                p_value.y = (bggr_g1 + bggr_g2 + bggr_g3 + bggr_g0) / 4;
                p_value.z = (bggr_b1 + bggr_b2 + bggr_b3 + bggr_b0) / 4;

            }
        }
    }
    else if(raw_format==IMAGE_FORMAT_RAW8_GBRG)
    {

        if(p_pos.x==0)
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int grbg_g0=*src;
                unsigned int grbg_b0=*(src+1);
                unsigned int grbg_r0=*(src+width);
                unsigned int grbg_g1=*(src+width+1);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g0+grbg_g1)/2;
                p_value.z=grbg_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+1);
                unsigned int grbg_r0=*(src+p_pos.y*width);
                unsigned int grbg_g1=*(src+p_pos.y*width+1);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g0+grbg_g1)/2;
                p_value.z=grbg_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int grbg_b0=*(src+p_pos.y*width);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_g1=*(src+p_pos.y*width+1);
                    unsigned int grbg_r0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_r1=*(src+(p_pos.y+1)*width+1);
                    p_value.x=(grbg_r1+grbg_r0)/2;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=grbg_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int grbg_g1=*(src+p_pos.y*width);
                    unsigned int grbg_b0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_b1=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_r0=*(src+p_pos.y*width+1);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width+1);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width+1);
                    p_value.x=grbg_r0;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=(grbg_b1+grbg_b0)/2;
                }

            }

        }
        else if(p_pos.x==(width-1))
        {
            if(p_pos.y==0)
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+p_pos.x-1);
                unsigned int grbg_r0=*(src+p_pos.x);
                unsigned int grbg_b0=*(src+(p_pos.x+1)*width-1);
                unsigned int grbg_g1=*(src+p_pos.x+width);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g1+grbg_g0)/2;
                p_value.z=grbg_b0;
            }
            else if(p_pos.y==(height-1))
            {
                p_value.a=255;
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width-1);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                unsigned int grbg_b0=*(src+p_pos.y*width-1);
                unsigned int grbg_g1=*(src+p_pos.y*width);
                p_value.x=grbg_r0;
                p_value.y=(grbg_g1+grbg_g0)/2;
                p_value.z=grbg_b0;
            }
            else
            {
                if(p_pos.y%2)
                {
                    p_value.a=255;
                    unsigned int grbg_g1=*(src+p_pos.y*width);
                    unsigned int grbg_r0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_r1=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_b0=*(src+p_pos.y*width-1);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width-1);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width-1);
                    p_value.x=(grbg_r1+grbg_r0)/2;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=grbg_b0;
                }
                else{
                    p_value.a=255;
                    unsigned int grbg_r0=*(src+p_pos.y*width);
                    unsigned int grbg_g0=*(src+(p_pos.y-1)*width);
                    unsigned int grbg_g2=*(src+(p_pos.y+1)*width);
                    unsigned int grbg_g1=*(src+p_pos.y*width-1);
                    unsigned int grbg_b0=*(src+(p_pos.y-1)*width-1);
                    unsigned int grbg_b1=*(src+(p_pos.y+1)*width-1);
                    p_value.x=grbg_r0;
                    p_value.y=(grbg_g1+grbg_g2+grbg_g0)/3;
                    p_value.z=(grbg_b1+grbg_b0)/2;
                }

            }
        }
        else
        {
            if((p_pos.x%2==0)&&(p_pos.y%2==0))
            {

                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1+grbg_r0)/2;
                p_value.y = (grbg_g0+grbg_g1 + grbg_g2 + grbg_g3 + grbg_g4) / 5;
                p_value.z = (grbg_b1 + grbg_b0 ) / 2;
            }
            else if((p_pos.x%2==0)&&(p_pos.y%2==1))
            {
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_r0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_r2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_r3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_b0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1 + grbg_r2 + grbg_r3 + grbg_r0) / 4;
                p_value.y = (grbg_g1 + grbg_g2 + grbg_g3 + grbg_g0) / 4;
                p_value.z = grbg_b0;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==0))
            {
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_g1=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_g2=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_b1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_b2=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_b3=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_r0=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x =  grbg_r0;
                p_value.y = (grbg_g1 + grbg_g2 + grbg_g3 + grbg_g0) / 4;
                p_value.z = (grbg_b1 + grbg_b2 + grbg_b3 + grbg_b0) / 4;
            }
            else if((p_pos.x%2==1)&&(p_pos.y%2==1))
            {
                unsigned int grbg_b0=*(src+(p_pos.y-1)*width+p_pos.x);
                unsigned int grbg_b1=*(src+(p_pos.y+1)*width+p_pos.x);
                unsigned int grbg_r0=*(src+p_pos.y*width+p_pos.x-1);
                unsigned int grbg_r1=*(src+p_pos.y*width+p_pos.x+1);
                unsigned int grbg_g0=*(src+(p_pos.y-1)*width+p_pos.x-1);
                unsigned int grbg_g1=*(src+(p_pos.y-1)*width+p_pos.x+1);
                unsigned int grbg_g3=*(src+(p_pos.y+1)*width+p_pos.x-1);
                unsigned int grbg_g4=*(src+(p_pos.y+1)*width+p_pos.x+1);
                unsigned int grbg_g2=*(src+(p_pos.y)*width+p_pos.x);
                p_value.a = 255;
                p_value.x = (grbg_r1+grbg_r0)/2;
                p_value.y = (grbg_g0+grbg_g1 + grbg_g2 + grbg_g3 + grbg_g4) / 5;
                p_value.z = (grbg_b1 + grbg_b0 ) / 2;
            }
        }
    }
    else if(raw_format==IMAGE_FORMAT_RAW10_RGGB)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW10_GRBG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW10_BGGR)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW10_GBRG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW12_RGGB)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW12_GRBG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW12_BGGR)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW12_GBRG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW16_RGGB)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW16_GRBG)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW16_BGGR)
    {
    }
    else if(raw_format==IMAGE_FORMAT_RAW16_GBRG)
    {
    }
    else
    {
        LOGE("not supported raw format %d,%s ",raw_format,mapFormatToString(raw_format).c_str());
        return -1;
    }
#endif
    return 0;
}

int setRAWValueByFormat(unsigned char *src, unsigned int width, unsigned int height, PixValue &p_value, PixPos &p_pos, int raw_format)
{
    LOG_CHECK_COND_RETURN(src == nullptr, -1, "src is nullptr");
    if (isRAWFormat((ImgFormat)raw_format) == false)
    {
        LOGE("only support raw formats to set");
        return -1;
    }
#if 1
    if (raw_format == IMAGE_FORMAT_RAW8_RGGB)
    {
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = p_value.x;
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = p_value.y;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = p_value.y;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = p_value.z;
    }
    else if (raw_format == IMAGE_FORMAT_RAW8_GRBG)
    {
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = p_value.y;
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = p_value.x;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = p_value.z;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = p_value.y;
    }
    else if (raw_format == IMAGE_FORMAT_RAW8_BGGR)
    {
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = p_value.z;
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = p_value.y;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = p_value.y;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = p_value.x;
    }
    else if (raw_format == IMAGE_FORMAT_RAW8_GBRG)
    {
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = p_value.y;
        *(src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = p_value.z;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = p_value.x;
        *(src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = p_value.y;
    }
    else if (raw_format == IMAGE_FORMAT_RAW10_RGGB)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (r << 2) | (r >> 6);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 2) | (g >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 2) | (g >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (b << 2) | (b >> 6);
    }
    else if (raw_format == IMAGE_FORMAT_RAW10_GRBG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 2) | (g >> 6);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (r << 2) | (r >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (b << 2) | (b >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 2) | (g >> 6);
    }
    else if (raw_format == IMAGE_FORMAT_RAW10_BGGR)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (b << 2) | (b >> 6);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 2) | (g >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 2) | (g >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (r << 2) | (r >> 6);
    }
    else if (raw_format == IMAGE_FORMAT_RAW10_GBRG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 2) | (g >> 6);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (b << 2) | (b >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (r << 2) | (r >> 6);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 2) | (g >> 6);
    }
    else if (raw_format == IMAGE_FORMAT_RAW12_RGGB)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (r << 4) | (r >> 4);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 4) | (g >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 4) | (g >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (b << 4) | (b >> 4);
    }
    else if (raw_format == IMAGE_FORMAT_RAW12_GRBG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 4) | (g >> 4);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (r << 4) | (r >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (b << 4) | (b >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 4) | (g >> 4);
    }
    else if (raw_format == IMAGE_FORMAT_RAW12_BGGR)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (b << 4) | (b >> 4);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 4) | (g >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 4) | (g >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (r << 4) | (r >> 4);
    }
    else if (raw_format == IMAGE_FORMAT_RAW12_GBRG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 4) | (g >> 4);
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (b << 4) | (b >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (r << 4) | (r >> 4);
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 4) | (g >> 4);
    }
    else if (raw_format == IMAGE_FORMAT_RAW16_RGGB)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (r << 8) | r;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 8) | g;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 8) | g;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (b << 8) | b;
    }
    else if (raw_format == IMAGE_FORMAT_RAW16_GRBG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 8) | g;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (r << 8) | r;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (b << 8) | b;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 8) | g;
    }
    else if (raw_format == IMAGE_FORMAT_RAW16_BGGR)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (b << 8) | b;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (g << 8) | g;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (g << 8) | g;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (r << 8) | r;
    }
    else if (raw_format == IMAGE_FORMAT_RAW16_GBRG)
    {
        unsigned short *short_src = (unsigned short *)src;
        unsigned short r = p_value.x;
        unsigned short g = p_value.y;
        unsigned short b = p_value.z;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2) = (g << 8) | g;
        *(short_src + (p_pos.y / 2) * 2 * width + (p_pos.x / 2) * 2 + 1) = (b << 8) | b;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2) = (r << 8) | r;
        *(short_src + ((p_pos.y / 2) * 2 + 1) * width + (p_pos.x / 2) * 2 + 1) = (g << 8) | g;
    }
    else
    {
        LOGE("not supported raw format %d,%s ", raw_format, mapFormatToString(raw_format).c_str());
        return -1;
    }
#endif
    return 0;
}