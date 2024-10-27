#include <stdio.h>
#include <string>
#include <string.h>
#include <malloc.h>
#include <assert.h>
#include <math.h>
#include "log.h"
#include "imageppm.h"
#include "imagedefines.h"
int readP1DataFromFile(FILE *fp, unsigned char *&image, int width, int height, int bit)
{
    int ret = 0;
    return ret;
}

int readP2DataFromFile(FILE *fp, unsigned char *&image, int width, int height, int bit)
{
    int ret = 0;
    return ret;
}
int readP3DataFromFile(FILE *fp, unsigned char *&image, int width, int height, int bit)
{
    int ret = 0;
    return ret;
}
int readP4DataFromFile(FILE *fp, unsigned char *&image, int width, int height, int bit)
{
    int ret = 0;
    return ret;
}
int readP5DataFromFile(FILE *fp, unsigned char *&image, int width, int height, int bit)
{
    int ret = 0;
    return ret;
}
int readP6DataFromFile(FILE *fp, unsigned char *&image, int width, int height, int bit)
{
    assert(fp != NULL);
    assert(image != NULL);
    int ret = 0;
    int rgaSize = width * height * (bit / 8);
    int malloc_size = MALLOC_SIZE(image);
    if (malloc_size < rgaSize)
    {
        image = realloc(image, rgaSize);
    }
    fread(image, rgaSize, 1, fp);
    return ret;
}
int readPPMDataFromFile(const char *filename, unsigned char *&image, PPM_INFO_HEADER *header)
{
    FILE *fp = NULL;
    int ret = 0;
    char ppm_type[16] = {0};
    std::string str = "";
    fp = fopen(filename, "rb");
    // 读取图片格式(例如:"P6"
    char c;
    int part = 0;
    while (c = fgetc(fp))
    {
        if (c == '\n')
        {
            break;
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
        else if (c == '#')
        {
            while ((c == getc(fp)) != '\n')
                ;
            ungetc(c, fp);
        }
        else
            str.push_back(c);
    }
    if (strcasecmp(ppm_type, "P1"))
    {
        header->type = 0;
        ret=readP1DataFromFile(fp,image,header->width,header->height,8);
    }
    else if (strcasecmp(ppm_type, "P2"))
    {
        header->type = 1;
        ret=readP2DataFromFile(fp,image,header->width,header->height,8);
    }
    else if (strcasecmp(ppm_type, "P3"))
    {
        header->type = 2;
        ret=readP3DataFromFile(fp,image,header->width,header->height,8);
    }
    else if (strcasecmp(ppm_type, "P4"))
    {
        header->type = 3;
        ret=readP4DataFromFile(fp,image,header->width,header->height,8);
    }
    else if (strcasecmp(ppm_type, "P5"))
    {
        header->type = 4;
        ret=readP5DataFromFile(fp,image,header->width,header->height,8);
    }
    else if (strcasecmp(ppm_type, "P6"))
    {
        header->type = 5;
        ret=readP6DataFromFile(fp,image,header->width,header->height,8);
    }
    else
    {
        LOGE("unkown ppm format %s", ppm_type);
        ret = -1;
    }
    fclose(fp);
    return ret;
}

// 写ppm图像到文件
int writePPMDataToFile(const char *filename, unsigned char *image, PPM_INFO_HEADER *header)
{
    FILE *fp;
    int size = header->width * header->height * 3;
    fp = fopen(filename, "wb");
    // 写图片格式、宽高、最大像素值
    fprintf(fp, "P6\n%d %d\n255\n", header->width, header->height);
    // 写RGB数据
    fwrite(image, size, 1, fp);
    fclose(fp);
    return 0;
}