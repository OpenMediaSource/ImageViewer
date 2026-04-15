#ifndef _IMAGE_STB_H_
#define _IMAGE_STB_H_
#include <stdio.h>
#include <stdint.h>
#include "imagebmp.h"
#include "imagejpg.h"
#include "imagetiff.h"
#include "imageppm.h"

int PNGWrite(uint8_t * image,int pixelW,int pixelH,int pixelS,const char * filename);
int PNGRead(const char* filename,int& pixelW,int& pixelH,int& pixelS,uint8_t *& image);
#endif