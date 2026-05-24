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
int PpmRead(const char* filename,int & width,int &height,int& channels,int& type,unsigned char* &image)
{
	FILE* fp = NULL;
	int ret = 0;
	char ppm_type[16] = { 0 };
	std::string str = "";
	fp = fopen(filename, "rb");
	char c;
	int part = 0;
	int maxValue = 0;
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
				sscanf(str.c_str(), "%d %d", &width, &height);
				break;
			case 2:
				sscanf(str.c_str(), "%d", &maxValue);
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
		type = (PPMType)0;
		channels = 1;
		int dataSize = width * height;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
			if (ppm_shared_buf == nullptr)
			{
				ppm_shared_buf = std::make_shared<unsigned char>(image, [](unsigned char* p) {
					free(p);
					});
			}
			else
			{
				ppm_shared_buf.reset(image, [](unsigned char* p) {
					free(p);
					});
			}
		}
		ret = readASCIIDataFromFile(fp, image, width, height, 8);
	}
	else if (!strcmp(ppm_type, "P2"))
	{
		type = (PPMType)1;
		channels = 1;
		int dataSize = width * height;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
			if (ppm_shared_buf == nullptr)
			{
				ppm_shared_buf = std::make_shared<unsigned char>(image, [](unsigned char* p) {
					free(p);
					});
			}
			else
			{
				ppm_shared_buf.reset(image, [](unsigned char* p) {
					free(p);
					});
			}
		}
		ret = readASCIIDataFromFile(fp, image, width, height, 8);
	}
	else if (!strcmp(ppm_type, "P3"))
	{
		type = (PPMType)2;
		channels = 3;
		int dataSize = width * height * 3;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
			if (ppm_shared_buf == nullptr)
			{
				ppm_shared_buf = std::make_shared<unsigned char>(image, [](unsigned char* p) {
					free(p);
					});
			}
			else
			{
				ppm_shared_buf.reset(image, [](unsigned char* p) {
					free(p);
					});
			}
		}
		ret = readASCIIDataFromFile(fp, image, width, height, 24);
	}
	else if (!strcmp(ppm_type, "P4"))
	{
		type = (PPMType)3;
		channels = 1;
		int dataSize = width * height;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
			if (ppm_shared_buf == nullptr)
			{
				ppm_shared_buf = std::make_shared<unsigned char>(image, [](unsigned char* p) {
					free(p);
					});
			}
			else
			{
				ppm_shared_buf.reset(image, [](unsigned char* p) {
					free(p);
					});
			}
		}
		ret = readBinaryDataFromFile(fp, image, width, height, 8);
	}
	else if (!strcmp(ppm_type, "P5"))
	{
		type = (PPMType)4;
		channels = 1;
		int dataSize = width * height;
		if (image = NULL)
		{
			image = (uint8_t*)malloc(dataSize);
			if (ppm_shared_buf == nullptr)
			{
				ppm_shared_buf = std::make_shared<unsigned char>(image, [](unsigned char* p) {
					free(p);
					});
			}
			else
			{
				ppm_shared_buf.reset(image, [](unsigned char* p) {
					free(p);
					});
			}
		}
		ret = readBinaryDataFromFile(fp, image, width, height, 8);
	}
	else if (!strcmp(ppm_type, "P6"))
	{
		type = (PPMType)5;
		channels = 3;
		int dataSize = width * height * 3;
		if (image == NULL)
		{
			image = (uint8_t*)malloc(dataSize);
			if (ppm_shared_buf == nullptr)
			{
				ppm_shared_buf = std::make_shared<unsigned char>(image, [](unsigned char* p) {
					free(p);
					});
			}
			else
			{
				ppm_shared_buf.reset(image, [](unsigned char* p) {
					free(p);
					});
			}
		}
		ret = readBinaryDataFromFile(fp, image, width, height, 24);
	}
	else
	{
		LOGE("unkown ppm format %s", ppm_type);
		ret = -1;
	}
	fclose(fp);
	return ret;
}
int PpmWrite(const char* filename,int  width,int height,int channels,int type,unsigned char *image)
{
	FILE* fp;
	fp = fopen(filename, "wb");
	if (type == 0)
	{

	}
	else if (type == 1)
	{

	}
	else if (type == 2)
	{

	}
	else if (type == 3)
	{
		fprintf(fp, "P4\n%d %d\n1\n", width, height);
		int size = width * height;
		fwrite(image, size, 1, fp);
	}
	else if (type == 4)
	{
		fprintf(fp, "P5\n%d %d\n255\n", width, height);
		int size = width * height;
		fwrite(image, size, 1, fp);
	}
	else if (type == 5)
	{
		fprintf(fp, "P6\n%d %d\n255\n", width, height);
		int size = width * height * 3;
		fwrite(image, size, 1, fp);
	}

	fclose(fp);
	return 0;
}