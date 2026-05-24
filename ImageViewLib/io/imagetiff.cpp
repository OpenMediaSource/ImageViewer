// tiff_io.cpp
// A standalone TIFF reader/writer supporting RGB24 and RGB32.
// Compile: g++ -std=c++11 -o tiff_io tiff_io.cpp
// Usage example:
//   TIFFReader reader;
//   if (reader.load("input.tif")) {
//       int w = reader.width(), h = reader.height(), channels = reader.channels();
//       std::vector<uint8_t> rgb24(w * h * 3);
//       reader.getRGB24(rgb24.data());
//   }
//   TIFFWriter writer;
//   writer.write("output.tif", w, h, 3, rgb24.data());

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <memory>
#include <iostream>

#define TinyTIFF_EXPORTS
#include "imagetiff/tinytiffreader.hxx"
#include "imagetiff/tinytiff_tools.hxx"
#include <memory>
int TiffRead(const char* filename, int& width, int& height, int& channels, unsigned char*& image)
{
	static std::shared_ptr<unsigned char> tiff_shared_buf = nullptr;
	int ret = -1;
	TinyTIFFReaderFile* tiffr = NULL;
	tiffr = TinyTIFFReader_open(filename);
	if (!tiffr) {
		std::cout << "    ERROR reading (not existent, not accessible or no TIFF file)\n";
		return -1;
	}
	else {
		width = TinyTIFFReader_getWidth(tiffr);
		height = TinyTIFFReader_getHeight(tiffr);
		const uint16_t bitspersample = TinyTIFFReader_getBitsPerSample(tiffr, 0);
		channels = bitspersample / 8;
		uint32_t frames = TinyTIFFReader_countFrames(tiffr);
		const uint32_t  dataSize = width * height * channels;
		if (image == NULL)
		{
			image = (uint8_t*)malloc(dataSize);
			if (tiff_shared_buf == nullptr)
			{
				tiff_shared_buf = std::make_shared<unsigned char>(image, [](unsigned char* p) {
					free(p);
					});
			}
			else
			{
				tiff_shared_buf.reset(image, [](unsigned char* p) {
					free(p);
					});
			}
		}
		TinyTIFFReader_getSampleData(tiffr, image, 0);
		ret = TinyTIFFReader_wasError(tiffr);
		if (ret) {
			std::cout << " " << TinyTIFFReader_getLastError(tiffr) << " " << std::endl;
			TinyTIFFReader_close(tiffr);
			return ret;
		}
		///////////////////////////////////////////////////////////////////
		// HERE WE CAN DO SOMETHING WITH THE SAMPLE FROM THE IMAGE 
		// IN image (ROW-MAJOR!)
		// Note: That you may have to typecast the array image to the
		// datatype used in the TIFF-file. You can get the size of each
		// sample in bits by calling TinyTIFFReader_getBitsPerSample() and
		// the datatype by calling TinyTIFFReader_getSampleFormat().
		///////////////////////////////////////////////////////////////////
	}
	TinyTIFFReader_close(tiffr);
	return 0;
}
int TiffWrite(const char* filename, int width, int height, int channels, unsigned char* image)
{
	TinyTIFFWriterFile* tif = TinyTIFFWriter_open(filename, 8, 1, 0, width, height,
		(channels == 3 ? TinyTIFFWriter_RGB : TinyTIFFWriter_RGBA));
	if (tif) {
		for (uint16_t frame = 0; frame < 1; frame++) {
			TinyTIFFWriter_writeImage(tif, image);
		}
		TinyTIFFWriter_close(tif);
	}
	return 0;
}