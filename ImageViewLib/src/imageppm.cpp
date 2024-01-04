#include <stdio.h>
#include <string>
#include <string.h>
#include <malloc.h>
#include <assert.h>
#include "imageppm.h"
#include "imagedefines.h"

int read_ppm_to_mem(const char* filename,unsigned char* image,PPM_INFO_HEADER* header)
{
    FILE* fp = NULL;
    int num_chars = 0;
    std::string str="";
    fp = fopen(filename, "rb");
    // 读取图片格式(例如:"P6"
    char c;
    int part=0;
    while(c = fgetc(fp))
    {
        if(c=='\n')
        {
            break;
            switch (part)
            {
            case 0:
                strcpy(header->type,str.c_str());
                break;
            case 1:
                sscanf(str.c_str(),"%d %d", &header->width, &header->height);
                break;
            case 2:
                sscanf(str.c_str(),"%d", &header->maxValue);
                break;
            default:
                break;
            }
            str.clear();
            part++;
        }
        else if(c=='#')
        {
            while ((c==getc(fp)) != '\n');
            ungetc(c,fp);
        }
        else
            str.push_back(c);
    }
    int rgaSize=header->width*header->height*3;
    int malloc_size=MALLOC_SIZE(image);
    if(malloc_size<rgaSize)
    {
        realloc(image,rgaSize);
    }
    fread(image, rgaSize, 1, fp);
    fclose(fp);
    return 0;
}
 
// 写ppm图像到文件
int write_ppm_to_file(const char* filename,unsigned char *image,PPM_INFO_HEADER* header)
{
    FILE* fp;
    int size=header->width*header->height*3;
    fp = fopen(filename, "wb");
    // 写图片格式、宽高、最大像素值
    fprintf(fp,"P6\n%d %d\n255\n",header->width,header->height);
    // 写RGB数据
    fwrite(image, size, 1, fp);
    fclose(fp);
    return 0;
}