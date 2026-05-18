#ifndef _IMAGE_STB_H_
#define _IMAGE_STB_H_
#include "imagebmp.h"
#include "imagejpg.h"
#include "imagetiff.h"
#include "imageppm.h"
#include "imagegif.h"
int PngWrite(const char* filename, int pixelW, int pixelH, int pixelS,uint8_t* image );
//******************StbRead Suppoted Format************************* */
//   JPEG baseline & progressive (12 bpc/arithmetic not supported, same as stock IJG lib)
//   PNG 1/2/4/8/16-bit-per-channel
//   TGA (not sure what subset, if a subset)
//   BMP non-1bpp, non-RLE
//   PSD (composited view only, no extra channels, 8/16 bit-per-channel)

//   GIF (*comp always reports as 4-channel)
//   HDR (radiance rgbE format)
//   PIC (Softimage PIC)
//   PNM (PPM and PGM binary only)
//******************StbRead Suppoted Format************************* */
int StbRead(const char* filename, int& pixelW, int& pixelH, int& pixelS, uint8_t*& image);
#endif