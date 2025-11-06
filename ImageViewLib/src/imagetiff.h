#ifndef _IMAGE_TIFF_H_
#define _IMAGE_TIFF_H_
#include <stdio.h>

typedef struct
{
	short endian;
	short magic;
	unsigned long ifd_offset;
} IFH;

typedef struct
{
	short tag;
	short type;
	unsigned long size;
	unsigned long val_offset;
} DE;
typedef struct
{
	short n;
	DE* p;
	unsigned long next_ifd_offset;
} IFD;

char Tiff_read(unsigned char* Image, const char* Path);
char Tiff_write(unsigned char const* Image, unsigned int w, unsigned int h, unsigned char channel, const char* Path);
#endif