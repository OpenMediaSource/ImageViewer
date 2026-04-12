#include "imagejpg.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <iostream>
#include <memory>

#define USING_STD_JPG 0

#if !USING_STD_JPG
#include "tinyjpg.h"
#endif
static std::shared_ptr<unsigned char> jpeg_shared_buf = nullptr;
int JpegRead(const char* filename, unsigned char*& image, JPEG_INFO_HEADER* header)
{
	unsigned char* img = stbi_load(filename, &header->width, &header->height, &header->channels, 0);
	if (img == nullptr) {
		std::cerr << "Error: Failed to load image 'input.jpg'" << std::endl;
		return -1;
	}
	if (jpeg_shared_buf == nullptr)
	{
		jpeg_shared_buf = std::make_shared<unsigned char>(img, [](char* p) {
			stbi_image_free(p);
			});
	}
	else
	{
		jpeg_shared_buf.reset(img, [](unsigned char* p) {
			stbi_image_free(p);
			});
	}
	image = img;
	return 0;
}
int JpegWrite(const char* filename, unsigned char* image, JPEG_INFO_HEADER* header)
{
	int ret = 0;
#if USING_STD_JPG
	if (ret = stbi_write_jpg(filename, header->width, header->height, header->channels, image, header->quality)) {
		std::cout << "Image saved successfully as 'output.jpg'" << std::endl;
	}
#else
	int quality = header->quality;
	int width = header->width;
	int height = header->height;
	int num_components = header->channels;
	ret = tje_encode_to_file_at_quality(filename, quality, width, height, num_components, image);
#endif
	return ret;
}