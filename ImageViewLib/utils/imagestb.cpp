
#include <iostream>
#include <memory>
#include <stdio.h>
#include <stdint.h>
#ifndef STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#endif
#ifndef STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#endif


#include "imagestb.h"
static std::shared_ptr<unsigned char> stb_shared_buf = nullptr;

int StbRead(const char* filename, int& pixelW, int& pixelH, int& pixelS, uint8_t*& image)
{
	unsigned char* img = stbi_load(filename, &pixelW, &pixelH, &pixelS, 0);
	if (img == nullptr) {
		std::cerr << "Error: Failed to load image 'input.jpg'" << std::endl;
		return -1;
	}

	if (stb_shared_buf == nullptr)
	{
		stb_shared_buf = std::make_shared<unsigned char>(img, [](char* p) {
			free(p);
			});
	}
	else
	{
		stb_shared_buf.reset(img, [](unsigned char* p) {
			free(p);
			});
	}
	image = img;
	return 0;
}
int PngWrite(const char* filename, int pixelW, int pixelH, int pixelS, uint8_t* image)
{
	int ret = 0;
	if (ret = stbi_write_png(filename, pixelW, pixelH, pixelS, image, pixelW * pixelS)) {
		std::cout << "Image saved successfully as 'output.jpg'" << std::endl;
	}
	return ret;
}