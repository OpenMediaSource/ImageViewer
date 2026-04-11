
#include <iostream>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "imagestb.h"
int PNGRead(const char* filename,int& pixelW,int& pixelH,int& pixelS,uint8_t *& image)
{
	unsigned char* img = stbi_load(filename, &pixelW, &pixelH, &pixelS, 0);
	if (img == nullptr) {
		std::cerr << "Error: Failed to load image 'input.jpg'" << std::endl;
		return -1;
	}
	memcpy(image, img, pixelW * pixelH * pixelS);
	stbi_image_free(img);
	return 0;
}
int PNGWrite(uint8_t * image,int pixelW,int pixelH,int pixelS,const char * filename)
{
	int ret = 0;
	if (ret = stbi_write_png(filename, pixelW, pixelH, pixelS, image, pixelW * pixelS)) {
		std::cout << "Image saved successfully as 'output.jpg'" << std::endl;
	}
	return ret;
}