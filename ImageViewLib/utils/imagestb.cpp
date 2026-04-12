
#include <iostream>
#include <memory>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "imagestb.h"
static std::shared_ptr<unsigned char> png_shared_buf = nullptr;

int PNGRead(const char* filename, int& pixelW, int& pixelH, int& pixelS, uint8_t*& image)
{
	unsigned char* img = stbi_load(filename, &pixelW, &pixelH, &pixelS, 0);
	if (img == nullptr) {
		std::cerr << "Error: Failed to load image 'input.jpg'" << std::endl;
		return -1;
	}

	if (png_shared_buf == nullptr)
	{
		png_shared_buf = std::make_shared<unsigned char>(img, [](char* p) {
			free(p);
			});
	}
	else
	{
		png_shared_buf.reset(img, [](unsigned char* p) {
			free(p);
			});
	}
	image = img;
	return 0;
}
int PNGWrite(uint8_t* image, int pixelW, int pixelH, int pixelS, const char* filename)
{
	int ret = 0;
	if (ret = stbi_write_png(filename, pixelW, pixelH, pixelS, image, pixelW * pixelS)) {
		std::cout << "Image saved successfully as 'output.jpg'" << std::endl;
	}
	return ret;
}