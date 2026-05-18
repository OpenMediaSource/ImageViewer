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

// ---------------------------------------------------------------------
// TIFF constants and helper structures
// ---------------------------------------------------------------------
#pragma pack(push, 1)
struct TiffHeader {
	uint16_t byteOrder;     // 'II' (0x4949) little-endian, 'MM' (0x4D4D) big-endian
	uint16_t magic;         // 42
	uint32_t ifdOffset;     // offset to first Image File Directory
};

struct TiffTag {
	uint16_t tag;
	uint16_t type;
	uint32_t count;
	uint32_t value;         // may store the actual value or an offset
};
#pragma pack(pop)

// Known TIFF tags
enum TiffTags {
	TIFF_TAG_IMAGE_WIDTH = 0x0100,
	TIFF_TAG_IMAGE_LENGTH = 0x0101,
	TIFF_TAG_BITS_PER_SAMPLE = 0x0102,
	TIFF_TAG_COMPRESSION = 0x0103,
	TIFF_TAG_PHOTOMETRIC_INTERPRETATION = 0x0106,
	TIFF_TAG_STRIP_OFFSETS = 0x0111,
	TIFF_TAG_SAMPLES_PER_PIXEL = 0x0115,
	TIFF_TAG_ROWS_PER_STRIP = 0x0116,
	TIFF_TAG_STRIP_BYTE_COUNTS = 0x0117,
	TIFF_TAG_PLANAR_CONFIGURATION = 0x011C,
};

enum TiffTypes {
	TIFF_TYPE_BYTE = 1,
	TIFF_TYPE_ASCII = 2,
	TIFF_TYPE_SHORT = 3,
	TIFF_TYPE_LONG = 4,
	TIFF_TYPE_RATIONAL = 5,
};

// ---------------------------------------------------------------------
// Helper: read/write with endian awareness
// ---------------------------------------------------------------------
class EndianStream {
public:
	EndianStream(FILE* f, bool littleEndian) : m_file(f), m_littleEndian(littleEndian) {}

	uint16_t readU16() {
		uint16_t v;
		if (fread(&v, 2, 1, m_file) != 1) return 0;
		if (!m_littleEndian) v = swap16(v);
		return v;
	}

	uint32_t readU32() {
		uint32_t v;
		if (fread(&v, 4, 1, m_file) != 1) return 0;
		if (!m_littleEndian) v = swap32(v);
		return v;
	}

	void writeU16(uint16_t v) {
		if (!m_littleEndian) v = swap16(v);
		fwrite(&v, 2, 1, m_file);
	}

	void writeU32(uint32_t v) {
		if (!m_littleEndian) v = swap32(v);
		fwrite(&v, 4, 1, m_file);
	}

	uint16_t swap16(uint16_t x) { return (x >> 8) | ((x & 0xFF) << 8); }
	uint32_t swap32(uint32_t x) {
		return ((x & 0xFF) << 24) | ((x & 0xFF00) << 8) |
			((x >> 8) & 0xFF00) | ((x >> 24) & 0xFF);
	}
private:
	FILE* m_file;
	bool m_littleEndian;
};

// ---------------------------------------------------------------------
// TIFF Reader – decodes uncompressed RGB TIFF
// ---------------------------------------------------------------------
class TIFFReader {
public:
	bool load(const std::string& filename) {
		FILE* file = fopen(filename.c_str(), "rb");
		if (!file) return false;

		// Read header
		TiffHeader header;
		if (fread(&header, sizeof(header), 1, file) != 1) {
			fclose(file);
			return false;
		}
		bool littleEndian = (header.byteOrder == 0x4949);
		if ((littleEndian && header.byteOrder != 0x4949) ||
			(!littleEndian && header.byteOrder != 0x4D4D)) {
			fclose(file);
			return false;
		}
		if (header.magic != 42) {
			fclose(file);
			return false;
		}

		EndianStream stream(file, littleEndian);
		// Seek to first IFD
		fseek(file, header.ifdOffset, SEEK_SET);

		// Read IFD entries
		uint16_t numEntries = stream.readU16();
		if (numEntries == 0) {
			fclose(file);
			return false;
		}

		// Parse tags
		int width = 0, height = 0, samplesPerPixel = 0, bitsPerSample = 0;
		int compression = 0, photometric = 0, planarConfig = 1; // default chunky
		std::vector<uint32_t> stripOffsets, stripByteCounts;
		uint32_t rowsPerStrip = 0;

		for (int i = 0; i < numEntries; ++i) {
			TiffTag tag;
			fread(&tag, sizeof(tag), 1, file);
			if (!littleEndian) {
				tag.tag = swap16(tag.tag);
				tag.type = swap16(tag.type);
				tag.count = swap32(tag.count);
				tag.value = swap32(tag.value);
			}

			switch (tag.tag) {
			case TIFF_TAG_IMAGE_WIDTH:
				if (tag.type == TIFF_TYPE_SHORT)
					width = tag.value & 0xFFFF;
				else if (tag.type == TIFF_TYPE_LONG)
					width = tag.value;
				break;
			case TIFF_TAG_IMAGE_LENGTH:
				if (tag.type == TIFF_TYPE_SHORT)
					height = tag.value & 0xFFFF;
				else if (tag.type == TIFF_TYPE_LONG)
					height = tag.value;
				break;
			case TIFF_TAG_SAMPLES_PER_PIXEL:
				samplesPerPixel = tag.value;
				break;
			case TIFF_TAG_BITS_PER_SAMPLE:
				if (tag.count == 1) {
					bitsPerSample = tag.value;
				}
				else {
					// For multiple samples, read the array
					fseek(file, tag.value, SEEK_SET);
					bitsPerSample = stream.readU16(); // assume first is same for all
				}
				break;
			case TIFF_TAG_COMPRESSION:
				compression = tag.value;
				break;
			case TIFF_TAG_PHOTOMETRIC_INTERPRETATION:
				photometric = tag.value;
				break;
			case TIFF_TAG_STRIP_OFFSETS:
				if (tag.count == 1) {
					stripOffsets.push_back(tag.value);
				}
				else {
					fseek(file, tag.value, SEEK_SET);
					for (uint32_t j = 0; j < tag.count; ++j)
						stripOffsets.push_back(stream.readU32());
				}
				break;
			case TIFF_TAG_STRIP_BYTE_COUNTS:
				if (tag.count == 1) {
					stripByteCounts.push_back(tag.value);
				}
				else {
					fseek(file, tag.value, SEEK_SET);
					for (uint32_t j = 0; j < tag.count; ++j)
						stripByteCounts.push_back(stream.readU32());
				}
				break;
			case TIFF_TAG_ROWS_PER_STRIP:
				rowsPerStrip = tag.value;
				break;
			case TIFF_TAG_PLANAR_CONFIGURATION:
				planarConfig = tag.value;
				break;
			}
		}

		// Validate required fields
		if (width == 0 || height == 0 || samplesPerPixel == 0 || bitsPerSample != 8 ||
			compression != 1 || photometric != 2 || planarConfig != 1) {
			fclose(file);
			return false;
		}

		// Read pixel data from strips
		m_width = width;
		m_height = height;
		m_channels = samplesPerPixel; // should be 3 for RGB, but could be 1 or 4
		m_data.resize(width * height * m_channels);

		if (rowsPerStrip == 0) rowsPerStrip = height; // single strip
		uint32_t strips = (height + rowsPerStrip - 1) / rowsPerStrip;
		if (stripOffsets.size() != strips || stripByteCounts.size() != strips) {
			fclose(file);
			return false;
		}

		uint8_t* dst = m_data.data();
		for (uint32_t s = 0; s < strips; ++s) {
			fseek(file, stripOffsets[s], SEEK_SET);
			// For chunky planar, we can read directly into destination
			// But careful: each strip may have padding rows; we compute rows in this strip
			uint32_t rowsInStrip = (s == strips - 1) ? height - s * rowsPerStrip : rowsPerStrip;
			uint32_t bytesPerRow = width * m_channels;
			uint32_t bytesNeeded = rowsInStrip * bytesPerRow;
			if (stripByteCounts[s] < bytesNeeded) {
				// some strips may have extra padding; read min
				bytesNeeded = stripByteCounts[s];
			}
			fread(dst, 1, bytesNeeded, file);
			dst += bytesNeeded;
		}

		fclose(file);
		return true;
	}

	int width() const { return m_width; }
	int height() const { return m_height; }
	int channels() const { return m_channels; }

	// Write RGB24 data to external buffer (3 bytes per pixel)
	void getRGB24(uint8_t* buffer) const {
		if (m_channels == 3) {
			memcpy(buffer, m_data.data(), m_width * m_height * 3);
		}
		else if (m_channels == 4) {
			// Convert RGBA to RGB by dropping alpha
			for (size_t i = 0; i < m_width * m_height; ++i) {
				buffer[i * 3] = m_data[i * 4];
				buffer[i * 3 + 1] = m_data[i * 4 + 1];
				buffer[i * 3 + 2] = m_data[i * 4 + 2];
			}
		}
		else {
			// Grayscale to RGB? Not implemented, just copy first channel
			for (size_t i = 0; i < m_width * m_height; ++i) {
				buffer[i * 3] = buffer[i * 3 + 1] = buffer[i * 3 + 2] = m_data[i];
			}
		}
	}

	// Write RGB32 data to external buffer (4 bytes per pixel, alpha=255)
	void getRGB32(uint8_t* buffer) const {
		for (size_t i = 0; i < m_width * m_height; ++i) {
			if (m_channels >= 3) {
				buffer[i * 4] = m_data[i * m_channels];
				buffer[i * 4 + 1] = m_data[i * m_channels + 1];
				buffer[i * 4 + 2] = m_data[i * m_channels + 2];
			}
			else {
				uint8_t g = m_data[i];
				buffer[i * 4] = buffer[i * 4 + 1] = buffer[i * 4 + 2] = g;
			}
			buffer[i * 4 + 3] = 255;
		}
	}

private:
	int m_width = 0, m_height = 0, m_channels = 0;
	std::vector<uint8_t> m_data;

	// Helper for byte swapping (if needed locally)
	uint16_t swap16(uint16_t x) { return (x >> 8) | ((x & 0xFF) << 8); }
	uint32_t swap32(uint32_t x) {
		return ((x & 0xFF) << 24) | ((x & 0xFF00) << 8) |
			((x >> 8) & 0xFF00) | ((x >> 24) & 0xFF);
	}
};

// ---------------------------------------------------------------------
// TIFF Writer – writes uncompressed RGB24 or RGB32 as RGB24 TIFF
// ---------------------------------------------------------------------
class TIFFWriter {
public:
	// Write TIFF file from RGB24 data (3 bytes per pixel)
	bool write(const std::string& filename, int width, int height,
		int channels, const uint8_t* data) {
		if (width <= 0 || height <= 0) return false;
		if (channels != 3 && channels != 4) return false;

		// Convert to RGB24 if needed
		std::vector<uint8_t> rgb24;
		const uint8_t* src = data;
		if (channels == 4) {
			rgb24.resize(width * height * 3);
			for (int i = 0; i < width * height; ++i) {
				rgb24[i * 3] = data[i * 4];
				rgb24[i * 3 + 1] = data[i * 4 + 1];
				rgb24[i * 3 + 2] = data[i * 4 + 2];
			}
			src = rgb24.data();
		}

		FILE* file = fopen(filename.c_str(), "wb");
		if (!file) return false;

		// Use little-endian byte order
		bool littleEndian = true;
		EndianStream stream(file, littleEndian);

		// Write header
		TiffHeader header;
		header.byteOrder = littleEndian ? 0x4949 : 0x4D4D;
		header.magic = 42;
		header.ifdOffset = sizeof(TiffHeader); // IFD right after header
		fwrite(&header, sizeof(header), 1, file);

		// Build IFD entries (simplified: single strip, no extra stuff)
		uint16_t numEntries = 9; // Number of tags we'll write
		stream.writeU16(numEntries);

		// Helper to write a tag entry (tag, type, count, value)
		auto writeTag = [&](uint16_t tag, uint16_t type, uint32_t count, uint32_t value) {
			TiffTag t;
			t.tag = tag;
			t.type = type;
			t.count = count;
			t.value = value;
			if (!littleEndian) {
				t.tag = swap16(t.tag);
				t.type = swap16(t.type);
				t.count = swap32(t.count);
				t.value = swap32(t.value);
			}
			fwrite(&t, sizeof(t), 1, file);
			};

		// ImageWidth (LONG)
		writeTag(TIFF_TAG_IMAGE_WIDTH, TIFF_TYPE_LONG, 1, width);
		// ImageLength (LONG)
		writeTag(TIFF_TAG_IMAGE_LENGTH, TIFF_TYPE_LONG, 1, height);
		// BitsPerSample (SHORT, 3 values)
		uint32_t bitsPerSampleOffset = 0; // will be filled later
		// We'll write the array of shorts after the IFD
		writeTag(TIFF_TAG_BITS_PER_SAMPLE, TIFF_TYPE_SHORT, 3, 0); // placeholder offset
		// Compression (SHORT) = 1 (no compression)
		writeTag(TIFF_TAG_COMPRESSION, TIFF_TYPE_SHORT, 1, 1);
		// PhotometricInterpretation (SHORT) = 2 (RGB)
		writeTag(TIFF_TAG_PHOTOMETRIC_INTERPRETATION, TIFF_TYPE_SHORT, 1, 2);
		// StripOffsets (LONG, 1 strip)
		uint32_t stripOffsetPos = ftell(file); // remember where we write the tag value
		writeTag(TIFF_TAG_STRIP_OFFSETS, TIFF_TYPE_LONG, 1, 0); // placeholder
		// SamplesPerPixel (SHORT) = 3
		writeTag(TIFF_TAG_SAMPLES_PER_PIXEL, TIFF_TYPE_SHORT, 1, 3);
		// RowsPerStrip (LONG) = height (single strip)
		writeTag(TIFF_TAG_ROWS_PER_STRIP, TIFF_TYPE_LONG, 1, height);
		// StripByteCounts (LONG, 1 strip)
		uint32_t stripByteCountPos = ftell(file);
		writeTag(TIFF_TAG_STRIP_BYTE_COUNTS, TIFF_TYPE_LONG, 1, 0); // placeholder
		// PlanarConfiguration (SHORT) = 1 (chunky)
		writeTag(TIFF_TAG_PLANAR_CONFIGURATION, TIFF_TYPE_SHORT, 1, 1);

		// Next IFD offset = 0 (no more IFDs)
		stream.writeU32(0);

		// Now write the value arrays that need to be stored elsewhere
		// BitsPerSample values: 8,8,8
		uint32_t bitsPerSampleArrayPos = ftell(file);
		stream.writeU16(8);
		stream.writeU16(8);
		stream.writeU16(8);
		// Update the BitsPerSample tag's value to point to this location
		fseek(file, bitsPerSampleOffset, SEEK_SET);
		uint32_t val = bitsPerSampleArrayPos;
		if (!littleEndian) val = stream.swap32(val);
		fwrite(&val, 4, 1, file);
		fseek(file, 0, SEEK_END);

		// Pixel data
		uint32_t pixelDataPos = ftell(file);
		uint32_t dataSize = width * height * 3;
		fwrite(src, 1, dataSize, file);

		// Update StripOffsets
		fseek(file, stripOffsetPos, SEEK_SET);
		val = pixelDataPos;
		if (!littleEndian) val = stream.swap32(val);
		fwrite(&val, 4, 1, file);
		// Update StripByteCounts
		fseek(file, stripByteCountPos, SEEK_SET);
		val = dataSize;
		if (!littleEndian) val = stream.swap32(val);
		fwrite(&val, 4, 1, file);

		fclose(file);
		return true;
	}

private:
	uint16_t swap16(uint16_t x) { return (x >> 8) | ((x & 0xFF) << 8); }
	uint32_t swap32(uint32_t x) {
		return ((x & 0xFF) << 24) | ((x & 0xFF00) << 8) |
			((x >> 8) & 0xFF00) | ((x >> 24) & 0xFF);
	}
};
#if 0
// ---------------------------------------------------------------------
// Example usage
// ---------------------------------------------------------------------
int main(int argc, char* argv[]) {
	if (argc < 3) {
		printf("Usage: %s <input.tif> <output.tif>\n", argv[0]);
		printf("Reads a TIFF, extracts RGB24, then writes it back.\n");
		return 1;
	}

	TIFFReader reader;
	if (!reader.load(argv[1])) {
		fprintf(stderr, "Failed to read %s (only uncompressed RGB TIFF supported)\n", argv[1]);
		return 1;
	}

	int w = reader.width();
	int h = reader.height();
	int ch = reader.channels();
	printf("TIFF info: %d x %d, %d channel(s)\n", w, h, ch);

	std::vector<uint8_t> rgb24(w * h * 3);
	reader.getRGB24(rgb24.data());

	TIFFWriter writer;
	if (!writer.write(argv[2], w, h, 3, rgb24.data())) {
		fprintf(stderr, "Failed to write %s\n", argv[2]);
		return 1;
	}

	printf("Successfully re-encoded and saved to %s\n", argv[2]);
	return 0;
}
#endif
static std::shared_ptr<unsigned char> tiff_shared_buf = nullptr;
int TiffRead(const char* filename, int& width, int& height, int& channels, unsigned char*& image)
{
	TIFFReader reader;
	if (!reader.load(filename)) {
		fprintf(stderr, "Failed to read %s\n", filename);
		return -1;
	}
	width = reader.width();
	height = reader.height();
	channels = reader.channels();
	int dataSize = width * height * channels;
	if (image == NULL)
	{
		image = (uint8_t*)malloc(dataSize);
	}
	if (tiff_shared_buf == nullptr)
	{
		tiff_shared_buf = std::make_shared<unsigned char>(image, [](char* p) {
			free(p);
			});
	}
	else
	{
		tiff_shared_buf.reset(image, [](unsigned char* p) {
			free(p);
			});
	}
	reader.getRGB24(image);
	return 0;
}
int TiffWrite(const char* filename, int width, int height, int channels, unsigned char* image)
{
	TIFFWriter writer;
	if (!writer.write(filename, width, height, channels, image)) {
		fprintf(stderr, "Failed to write %s\n", filename);
		return -1;
	}
	return 0;
}