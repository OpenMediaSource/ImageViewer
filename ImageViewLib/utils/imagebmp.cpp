#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <memory>
#include "imagebmp.h"
#include "imagedefines.h"

typedef struct BMP_COLOR_TBL_t
{
	uint8_t B;
	uint8_t G;
	uint8_t R;
	uint8_t A;
}BMP_COLOR_TBL;

typedef struct BMP_FILE_HEADER_t
{  
    uint32_t bfSize; 
    uint16_t bfReserved1; 
    uint16_t bfReserved2; 
    uint32_t bfOffBits;
}BMP_FILE_HEADER;//12 bytes
typedef struct BMP_INFO_HEADER_t
{
    uint32_t      biSize;
    int32_t       biWidth;
    int32_t       biHeight;
    uint16_t      biPlanes;
    uint16_t      biBitCount;
    uint32_t      biCompression;
    uint32_t      biSizeImage;
    int32_t       biXPelsPerMeter;
    int32_t       biYPelsPerMeter;
    uint32_t      biClrUsed;
    uint32_t      biClrImportant;
}BMP_INFO_HEADER;//40 bytes

static std::shared_ptr<unsigned char> bmp_shared_buf = nullptr;
int BmpRead(const char* path, uint32_t& pixelW, uint32_t& pixelH, uint32_t& pixelS, uint8_t*& dataPtr)
{
	FILE* fp = fopen(path, "rb");
	uint16_t bfType;
	BMP_FILE_HEADER bmpFileHeader_p = { 0 };
	BMP_INFO_HEADER bmpInfoHeader_p = { 0 };
	fread(&bfType, sizeof(bfType), 1, fp);
	fread(&bmpFileHeader_p, sizeof(BMP_FILE_HEADER), 1, fp);
	fread(&bmpInfoHeader_p, sizeof(BMP_INFO_HEADER), 1, fp);
	uint32_t channel = bmpInfoHeader_p.biBitCount >> 3;
	uint32_t dataSize = bmpInfoHeader_p.biWidth * bmpInfoHeader_p.biHeight * channel;
	uint32_t headerSize = sizeof(uint16_t) + sizeof(BMP_FILE_HEADER) + sizeof(BMP_INFO_HEADER);
	uint32_t rawDataSize = (bmpFileHeader_p.bfSize - bmpFileHeader_p.bfOffBits);
	int hasColorTable = (bmpFileHeader_p.bfOffBits == headerSize ? 0 : 1);
	printf("hasColorTable=%ld\n", hasColorTable);
	uint32_t colorTableSize = 0;
	if (hasColorTable)
	{
		colorTableSize = bmpFileHeader_p.bfOffBits - headerSize;
	}
	if (dataPtr)
	{
		dataPtr = (uint8_t *)malloc(dataSize);
	}
	else
	{
		uint32_t malloc_size = MALLOC_SIZE(dataPtr);
		if (malloc_size < dataSize)
		{
		    dataPtr = (uint8_t *)realloc(dataPtr, dataSize);
		    printf("buffer remolloc=%p\n", dataPtr);
		}
	}
	if (bmp_shared_buf == nullptr)
	{
		bmp_shared_buf = std::make_shared<unsigned char>(dataPtr, [](char* p) {
			free(p);
			});
	}
	else
	{
		bmp_shared_buf.reset(dataPtr, [](unsigned char* p) {
			free(p);
			});
	}
	if (colorTableSize > 0)
	{
		uint8_t* table = (uint8_t*)malloc(colorTableSize);
		fread(table, 1, colorTableSize, fp);
		printf("bfType: %d %d [%c%c] \n", bfType & 0xff, bfType >> 8, bfType & 0xff, bfType >> 8);
		uint8_t* raw = (uint8_t*)malloc(rawDataSize);
		// fread(raw,sizeof(uint8_t),raw_dataSize,fp);
		for (uint32_t i = 0; i < bmpInfoHeader_p.biHeight; i++)
		{
			fread((raw)+(bmpInfoHeader_p.biHeight - i - 1) * bmpInfoHeader_p.biWidth * channel, sizeof(uint8_t), bmpInfoHeader_p.biWidth * channel, fp);
		}
		BMP_COLOR_TBL* tbl_array = (BMP_COLOR_TBL*)table;
		for (uint32_t i = 0; i < bmpInfoHeader_p.biHeight; i++)
		{
			uint8_t* write_line_ptr = (dataPtr)+(bmpInfoHeader_p.biHeight - i - 1) * bmpInfoHeader_p.biWidth * channel;
			uint8_t* raw_line_ptr = (raw)+(bmpInfoHeader_p.biHeight - i - 1) * bmpInfoHeader_p.biWidth * channel;
			for (uint32_t j = 0; j < bmpInfoHeader_p.biWidth; j++)
			{
				uint8_t v = raw_line_ptr[j];
				BMP_COLOR_TBL tbl_array_ = tbl_array[v];
				write_line_ptr[j * channel + 0] = tbl_array_.B;
				write_line_ptr[j * channel + 1] = tbl_array_.G;
				write_line_ptr[j * channel + 2] = tbl_array_.R;
			}
		}
		bmpInfoHeader_p.biBitCount = channel << 3;
		bmpInfoHeader_p.biSizeImage = rawDataSize;
		free(table);
		free(raw);
	}
	else
	{
		printf("bfType: %d %d [%c%c] \n", bfType & 0xff, bfType >> 8, bfType & 0xff, bfType >> 8);
		for (uint32_t i = 0; i < bmpInfoHeader_p.biHeight; i++)
		{
			fread(dataPtr + (bmpInfoHeader_p.biHeight - i - 1) * bmpInfoHeader_p.biWidth * channel, sizeof(uint8_t), bmpInfoHeader_p.biWidth * channel, fp);
		}
	}
	fclose(fp);
	pixelW = bmpInfoHeader_p.biWidth;
	pixelH = bmpInfoHeader_p.biHeight;
	pixelS = bmpInfoHeader_p.biBitCount / 8;
	return 0;
}

int BmpWrite(uint8_t* data_p, uint32_t pixelW, uint32_t pixelH, uint32_t pixelS, const char* path)
{
	// s0 compute key parameters info
	uint32_t imageSize = pixelW * pixelH * pixelS;
	uint32_t bitsPerPixel = pixelS << 3;
	uint32_t imageDataOffsetFromHead = 2 + sizeof(BMP_INFO_HEADER) + sizeof(BMP_FILE_HEADER);
	uint32_t imageDataOffsetFromFileHeader = sizeof(BMP_INFO_HEADER);
	uint32_t fileSize = 2 + imageSize + sizeof(BMP_INFO_HEADER) + sizeof(BMP_FILE_HEADER);
	FILE* fp = fopen(path, "wb");
	// s1 save 'B' 'M'
	char Format_BM[2] = { 'B', 'M' };
	fwrite(Format_BM, sizeof(char), 2, fp);
	// s2 save 12 bytes File Header
	BMP_FILE_HEADER fileHeader;
	fileHeader.bfOffBits = imageDataOffsetFromHead;
	fileHeader.bfSize = fileSize;
	fileHeader.bfReserved1 = 0;
	fileHeader.bfReserved2 = 0;
	fwrite(&fileHeader, sizeof(BMP_FILE_HEADER), 1, fp);
	// s3 save 40 bytes Info Header
	BMP_INFO_HEADER infoHeader;
	infoHeader.biSize = imageDataOffsetFromFileHeader;
	infoHeader.biWidth = pixelW;
	infoHeader.biHeight = pixelH;
	infoHeader.biPlanes = 1;
	infoHeader.biBitCount = bitsPerPixel;
	infoHeader.biCompression = 0;
	infoHeader.biSizeImage = imageSize;
	infoHeader.biXPelsPerMeter = 37795;
	infoHeader.biYPelsPerMeter = 37795;
	infoHeader.biClrUsed = 0;
	infoHeader.biClrImportant = 0;
	fwrite(&infoHeader, sizeof(BMP_INFO_HEADER), 1, fp);
	// s4 save image data with inversed lines
	for (uint32_t i = 0; i < pixelH; i++)
	{
		fwrite(data_p + (pixelH - i - 1) * (pixelW * pixelS), sizeof(uint8_t), pixelW * pixelS, fp);
	}
	fclose(fp);
	return 0;
}