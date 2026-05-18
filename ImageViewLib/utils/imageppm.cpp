#include <stdio.h>
#include <string>
#include <string.h>
#include <malloc.h>
#include <memory>
#include <assert.h>
#include <math.h>
#include "log.h"
#include "imageppm.h"
#include "imagedefines.h"
int readASCIIDataFromFile(FILE* fp, unsigned char*& image, int width, int height, int bit)
{
	int ret = 0;
	std::string str = "";
	char c;
	int cnt = 0;
	int pix_cnt = 0;
	char val[3] = {};
	int pix_stride = bit / 8;
	while (c = fgetc(fp))
	{
		if (c == ' ' || c == '\n')
		{
			char assci[32] = { 0 };
			memcpy(assci, str.c_str(), str.size());
			sscanf(assci, "%c", &val[cnt]);
			cnt++;
			if (cnt == 3)
			{
				if (pix_stride == 3)
				{
					*(image + pix_cnt * pix_stride) = val[0];
					*(image + pix_cnt * pix_stride + 1) = val[1];
					*(image + pix_cnt * pix_stride + 2) = val[2];
				}
				else if (pix_stride == 1)
				{
					*(image + pix_cnt * pix_stride) = val[0];
				}
				pix_cnt++;
			}
			str.clear();
		}
		else
			str.push_back(c);
	}
	return ret;
}
int readBinaryDataFromFile(FILE* fp, unsigned char*& image, int width, int height, int bit)
{
	int ret = 0;
	int malloc_size = (int)MALLOC_SIZE(image);
	int bufSize = width * height * (bit / 8);
	if (malloc_size < bufSize)
	{
		image = (unsigned char*)realloc(image, bufSize);
	}
	fread(image, bufSize, 1, fp);
	return ret;
}
static std::shared_ptr<unsigned char> ppm_shared_buf = nullptr;
int PpmRead(const char* filename, unsigned char*& image, PPM_INFO_HEADER* header)
{
	FILE* fp = NULL;
	int ret = 0;
	char ppm_type[16] = { 0 };
	std::string str = "";
	fp = fopen(filename, "rb");
	char c;
	int part = 0;
	while (c = fgetc(fp))
	{
		if (c == '\n')
		{
			switch (part)
			{
			case 0:
				strcpy(ppm_type, str.c_str());
				break;
			case 1:
				sscanf(str.c_str(), "%d %d", &header->width, &header->height);
				break;
			case 2:
				sscanf(str.c_str(), "%d", &header->maxValue);
				break;
			default:
				break;
			}
			str.clear();
			part++;
		}
		else
			str.push_back(c);
	}
	while (c = fgetc(fp))
	{
		if (c == '#')
		{
			while ((c == getc(fp)) != '\n');
			ungetc(c, fp);
		}
		else
			break;
	}
	if (!strcmp(ppm_type, "P1"))
	{
		header->type = (PPMType)0;
		header->channels = 1;
		int dataSize = header->width * header->height;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
		}
		else
		{
			uint32_t malloc_size = MALLOC_SIZE(image);
			if (malloc_size < dataSize)
			{
				image = (uint8_t*)realloc(image, dataSize);
				printf("buffer remolloc=%p\n", image);
			}
		}
		ret = readASCIIDataFromFile(fp, image, header->width, header->height, 8);
	}
	else if (!strcmp(ppm_type, "P2"))
	{
		header->type = (PPMType)1;
		header->channels = 1;
		int dataSize = header->width * header->height;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
		}
		else
		{
			uint32_t malloc_size = MALLOC_SIZE(image);
			if (malloc_size < dataSize)
			{
				image = (uint8_t*)realloc(image, dataSize);
				printf("buffer remolloc=%p\n", image);
			}
		}
		ret = readASCIIDataFromFile(fp, image, header->width, header->height, 8);
	}
	else if (!strcmp(ppm_type, "P3"))
	{
		header->type = (PPMType)2;
		header->channels = 3;
		int dataSize = header->width * header->height * 3;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
		}
		else
		{
			uint32_t malloc_size = MALLOC_SIZE(image);
			if (malloc_size < dataSize)
			{
				image = (uint8_t*)realloc(image, dataSize);
				printf("buffer remolloc=%p\n", image);
			}
		}
		ret = readASCIIDataFromFile(fp, image, header->width, header->height, 24);
	}
	else if (!strcmp(ppm_type, "P4"))
	{
		header->type = (PPMType)3;
		header->channels = 1;
		int dataSize = header->width * header->height;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
		}
		else
		{
			uint32_t malloc_size = MALLOC_SIZE(image);
			if (malloc_size < dataSize)
			{
				image = (uint8_t*)realloc(image, dataSize);
				printf("buffer remolloc=%p\n", image);
			}
		}
		ret = readBinaryDataFromFile(fp, image, header->width, header->height, 8);
	}
	else if (!strcmp(ppm_type, "P5"))
	{
		header->type = (PPMType)4;
		header->channels = 1;
		int dataSize = header->width * header->height;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
		}
		else
		{
			uint32_t malloc_size = MALLOC_SIZE(image);
			if (malloc_size < dataSize)
			{
				image = (uint8_t*)realloc(image, dataSize);
				printf("buffer remolloc=%p\n", image);
			}
		}
		ret = readBinaryDataFromFile(fp, image, header->width, header->height, 8);
	}
	else if (!strcmp(ppm_type, "P6"))
	{
		header->type = (PPMType)5;
		header->channels = 3;
		int dataSize = header->width * header->height * 3;
		if (image == NULL)
		{
			image = (uint8_t*)malloc(dataSize);
		}
		else
		{
			uint32_t malloc_size = MALLOC_SIZE(image);
			if (malloc_size < dataSize)
			{
				image = (uint8_t*)realloc(image, dataSize);
				printf("buffer remolloc=%p\n", image);
			}
		}
		ret = readBinaryDataFromFile(fp, image, header->width, header->height, 24);
	}
	else
	{
		LOGE("unkown ppm format %s", ppm_type);
		ret = -1;
	}
	if (ppm_shared_buf == nullptr)
	{
		ppm_shared_buf = std::make_shared<unsigned char>(image, [](char* p) {
			free(p);
			});
	}
	else
	{
		ppm_shared_buf.reset(image, [](unsigned char* p) {
			free(p);
			});
	}
	fclose(fp);
	return ret;
}

int PpmWrite(const char* filename, unsigned char* image, PPM_INFO_HEADER* header)
{
	FILE* fp;
	fp = fopen(filename, "wb");
	if (header->type == 0)
	{

	}
	else if (header->type == 1)
	{

	}
	else if (header->type == 2)
	{

	}
	else if (header->type == 3)
	{
		fprintf(fp, "P4\n%d %d\n1\n", header->width, header->height);
		int size = header->width * header->height;
		fwrite(image, size, 1, fp);
	}
	else if (header->type == 4)
	{
		fprintf(fp, "P5\n%d %d\n255\n", header->width, header->height);
		int size = header->width * header->height;
		fwrite(image, size, 1, fp);
	}
	else if (header->type == 5)
	{
		fprintf(fp, "P6\n%d %d\n255\n", header->width, header->height);
		int size = header->width * header->height * 3;
		fwrite(image, size, 1, fp);
	}

	fclose(fp);
	return 0;
}