// gif_io_cstdio.cpp
// A standalone GIF reader/writer supporting RGB24 and RGB32.
// File I/O uses C standard library (stdio.h) instead of C++ streams.
// Compile: g++ -std=c++11 -o gif_io gif_io_cstdio.cpp
// Usage:
//   GIFReader reader;
//   reader.load("input.gif");
//   std::vector<uint8_t> rgb24(reader.width() * reader.height() * 3);
//   reader.getRGB24(rgb24.data());
//   GIFWriter writer;
//   writer.write("output.gif", reader.width(), reader.height(), rgb24.data(), true);

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <map>
#include <memory>
#include <iostream>
// ---------------------------------------------------------------------
// LZW constants and helper classes (identical to before)
// ---------------------------------------------------------------------
const int GIF_CODE_START = 1 << 8;   // Clear code
const int GIF_CODE_END   = (1 << 8) + 1;
const int MAX_CODE_LEN   = 12;       // Max code size (bits)

#pragma pack(push, 1)
struct GIFHeader {
    char signature[3];
    char version[3];
};

struct LogicalScreenDesc {
    uint16_t width;
    uint16_t height;
    uint8_t packed;
    uint8_t bgColorIndex;
    uint8_t pixelAspectRatio;
};

struct ImageDesc {
    uint16_t left;
    uint16_t top;
    uint16_t width;
    uint16_t height;
    uint8_t packed;
};
#pragma pack(pop)

// ---------------------------- LZW Encoder ----------------------------
class LZWEncoder {
public:
    LZWEncoder(int initialCodeSize) : m_initialCodeSize(initialCodeSize) {
        m_minCodeSize = initialCodeSize;
        m_nextCode = GIF_CODE_END + 1;
        m_clearCode = GIF_CODE_START;
        m_endCode = GIF_CODE_END;
        for (int i = 0; i < (1 << initialCodeSize); ++i) {
            std::vector<uint8_t> entry;
            entry.push_back(static_cast<uint8_t>(i));
            m_dict.push_back(entry);
        }
        m_maxBits = MAX_CODE_LEN;
        m_curBits = initialCodeSize + 1;
    }

    std::vector<uint8_t> encode(const std::vector<uint8_t>& indices) {
        std::vector<uint8_t> output;
        m_bitBuffer = 0;
        m_bitCount = 0;

        writeCode(m_clearCode, output);

        std::vector<uint8_t> current;
        for (size_t i = 0; i < indices.size(); ++i) {
            std::vector<uint8_t> next = current;
            next.push_back(indices[i]);

            if (existsInDict(next)) {
                current = next;
            } else {
                int code = getDictCode(current);
                writeCode(code, output);

                if (m_nextCode < (1 << MAX_CODE_LEN)) {
                    m_dict.push_back(next);
                    m_nextCode++;
                }

                current.clear();
                current.push_back(indices[i]);

                if (m_nextCode == (1 << m_curBits) && m_curBits < m_maxBits) {
                    m_curBits++;
                }
            }
        }

        if (!current.empty()) {
            int code = getDictCode(current);
            writeCode(code, output);
        }

        writeCode(m_endCode, output);

        if (m_bitCount > 0) {
            output.push_back(static_cast<uint8_t>(m_bitBuffer));
        }

        return output;
    }

private:
    bool existsInDict(const std::vector<uint8_t>& seq) {
        for (size_t i = 0; i < m_dict.size(); ++i) {
            if (m_dict[i] == seq) return true;
        }
        return false;
    }

    int getDictCode(const std::vector<uint8_t>& seq) {
        for (size_t i = 0; i < m_dict.size(); ++i) {
            if (m_dict[i] == seq) return static_cast<int>(i);
        }
        return -1;
    }

    void writeCode(int code, std::vector<uint8_t>& out) {
        m_bitBuffer |= (static_cast<uint32_t>(code) << m_bitCount);
        m_bitCount += m_curBits;

        while (m_bitCount >= 8) {
            out.push_back(static_cast<uint8_t>(m_bitBuffer & 0xFF));
            m_bitBuffer >>= 8;
            m_bitCount -= 8;
        }
    }

    int m_initialCodeSize;
    int m_minCodeSize;
    int m_curBits;
    int m_maxBits;
    int m_clearCode;
    int m_endCode;
    int m_nextCode;
    uint32_t m_bitBuffer;
    int m_bitCount;
    std::vector<std::vector<uint8_t>> m_dict;
};

// ---------------------------- LZW Decoder ----------------------------
class LZWDecoder {
public:
    LZWDecoder(int codeSize) : m_minCodeSize(codeSize) {
        m_clearCode = GIF_CODE_START;
        m_endCode = GIF_CODE_END;
        initDict();
    }

    std::vector<uint8_t> decode(const std::vector<uint8_t>& compressed) {
        std::vector<uint8_t> output;
        m_bitBuffer = 0;
        m_bitCount = 0;
        m_curBits = m_minCodeSize + 1;
        m_nextCode = m_endCode + 1;
        size_t pos = 0;

        int oldCode = -1;
        while (true) {
            int code = readCode(compressed, pos);
            if (code < 0) break;

            if (code == m_clearCode) {
                initDict();
                m_curBits = m_minCodeSize + 1;
                oldCode = -1;
                continue;
            } else if (code == m_endCode) {
                break;
            } else {
                if (code < static_cast<int>(m_dict.size())) {
                    std::vector<uint8_t> entry = m_dict[code];
                    output.insert(output.end(), entry.begin(), entry.end());

                    if (oldCode != -1) {
                        std::vector<uint8_t> newEntry = m_dict[oldCode];
                        newEntry.push_back(entry[0]);
                        if (m_nextCode < (1 << MAX_CODE_LEN)) {
                            m_dict.push_back(newEntry);
                            m_nextCode++;
                            if (m_nextCode == (1 << m_curBits) && m_curBits < MAX_CODE_LEN) {
                                m_curBits++;
                            }
                        }
                    }
                    oldCode = code;
                } else if (code == m_nextCode) {
                    std::vector<uint8_t> entry = m_dict[oldCode];
                    entry.push_back(entry[0]);
                    output.insert(output.end(), entry.begin(), entry.end());

                    if (m_nextCode < (1 << MAX_CODE_LEN)) {
                        m_dict.push_back(entry);
                        m_nextCode++;
                        if (m_nextCode == (1 << m_curBits) && m_curBits < MAX_CODE_LEN) {
                            m_curBits++;
                        }
                    }
                    oldCode = code;
                } else {
                    break;
                }
            }
        }
        return output;
    }

private:
    void initDict() {
        m_dict.clear();
        for (int i = 0; i < (1 << m_minCodeSize); ++i) {
            std::vector<uint8_t> entry;
            entry.push_back(static_cast<uint8_t>(i));
            m_dict.push_back(entry);
        }
        m_dict.push_back(std::vector<uint8_t>()); // clear code placeholder
        m_dict.push_back(std::vector<uint8_t>()); // end code placeholder
        m_nextCode = m_endCode + 1;
    }

    int readCode(const std::vector<uint8_t>& data, size_t& pos) {
        while (m_bitCount < m_curBits && pos < data.size()) {
            m_bitBuffer |= (static_cast<uint32_t>(data[pos]) << m_bitCount);
            m_bitCount += 8;
            pos++;
        }
        if (m_bitCount < m_curBits) return -1;
        int code = m_bitBuffer & ((1 << m_curBits) - 1);
        m_bitBuffer >>= m_curBits;
        m_bitCount -= m_curBits;
        return code;
    }

    int m_minCodeSize;
    int m_curBits;
    int m_clearCode;
    int m_endCode;
    int m_nextCode;
    uint32_t m_bitBuffer;
    int m_bitCount;
    std::vector<std::vector<uint8_t>> m_dict;
};

// ---------------------------------------------------------------------
// Median‑Cut Color Quantizer (identical)
// ---------------------------------------------------------------------
struct RGBColor {
    uint8_t r, g, b;
    bool operator==(const RGBColor& other) const {
        return r == other.r && g == other.g && b == other.b;
    }
    bool operator<(const RGBColor& other) const {
        if (r != other.r) return r < other.r;
        if (g != other.g) return g < other.g;
        return b < other.b;
    }
};

class ColorQuantizer {
public:
    static bool quantize(const uint8_t* rgb24, int width, int height,
                         std::vector<uint32_t>& palette,
                         std::vector<uint8_t>& indices) {
        std::map<RGBColor, int> colorMap;
        int numPixels = width * height;
        for (int i = 0; i < numPixels; ++i) {
            RGBColor c;
            c.r = rgb24[i*3];
            c.g = rgb24[i*3+1];
            c.b = rgb24[i*3+2];
            colorMap[c]++;
        }

        std::vector<std::pair<RGBColor, int>> colors(colorMap.begin(), colorMap.end());
        if (colors.size() <= 256) {
            palette.clear();
            indices.resize(numPixels);
            int idx = 0;
            for (auto& entry : colors) {
                palette.push_back((entry.first.r << 16) | (entry.first.g << 8) | entry.first.b);
                entry.second = idx++;
            }
            for (int i = 0; i < numPixels; ++i) {
                RGBColor c;
                c.r = rgb24[i*3];
                c.g = rgb24[i*3+1];
                c.b = rgb24[i*3+2];
                indices[i] = static_cast<uint8_t>(colorMap[c]);
            }
            return true;
        }

        std::vector<RGBColor> colorList;
        for (auto& kv : colorMap) {
            colorList.push_back(kv.first);
        }
        std::vector<RGBColor> paletteColors;
        medianCut(colorList, 0, colorList.size(), 256, paletteColors);

        palette.clear();
        for (auto& c : paletteColors) {
            palette.push_back((c.r << 16) | (c.g << 8) | c.b);
        }

        indices.resize(numPixels);
        for (int i = 0; i < numPixels; ++i) {
            RGBColor c;
            c.r = rgb24[i*3];
            c.g = rgb24[i*3+1];
            c.b = rgb24[i*3+2];
            int best = 0;
            int bestDist = 256 * 256 * 3;
            for (size_t j = 0; j < paletteColors.size(); ++j) {
                int dr = c.r - paletteColors[j].r;
                int dg = c.g - paletteColors[j].g;
                int db = c.b - paletteColors[j].b;
                int dist = dr*dr + dg*dg + db*db;
                if (dist < bestDist) {
                    bestDist = dist;
                    best = static_cast<int>(j);
                }
            }
            indices[i] = static_cast<uint8_t>(best);
        }
        return true;
    }

private:
    static void medianCut(std::vector<RGBColor>& colors, int start, int end, int target, std::vector<RGBColor>& result) {
        if (result.size() >= static_cast<size_t>(target)) return;
        if (end - start <= 1) {
            if (result.size() < static_cast<size_t>(target)) {
                result.push_back(colors[start]);
            }
            return;
        }

        uint8_t minR = 255, maxR = 0, minG = 255, maxG = 0, minB = 255, maxB = 0;
        for (int i = start; i < end; ++i) {
            if (colors[i].r < minR) minR = colors[i].r;
            if (colors[i].r > maxR) maxR = colors[i].r;
            if (colors[i].g < minG) minG = colors[i].g;
            if (colors[i].g > maxG) maxG = colors[i].g;
            if (colors[i].b < minB) minB = colors[i].b;
            if (colors[i].b > maxB) maxB = colors[i].b;
        }
        int rangeR = maxR - minR;
        int rangeG = maxG - minG;
        int rangeB = maxB - minB;

        int axis = 0;
        int range = rangeR;
        if (rangeG > range) { axis = 1; range = rangeG; }
        if (rangeB > range) { axis = 2; range = rangeB; }

        if (axis == 0)
            std::sort(colors.begin() + start, colors.begin() + end,
                      [](const RGBColor& a, const RGBColor& b) { return a.r < b.r; });
        else if (axis == 1)
            std::sort(colors.begin() + start, colors.begin() + end,
                      [](const RGBColor& a, const RGBColor& b) { return a.g < b.g; });
        else
            std::sort(colors.begin() + start, colors.begin() + end,
                      [](const RGBColor& a, const RGBColor& b) { return a.b < b.b; });

        int median = (start + end) / 2;
        medianCut(colors, start, median, target, result);
        medianCut(colors, median, end, target, result);
    }
};

// ---------------------------------------------------------------------
// GIF Reader – using C stdio FILE*
// ---------------------------------------------------------------------
class GIFReader {
public:
    bool load(const std::string& filename) {
        FILE* file = fopen(filename.c_str(), "rb");
        if (!file) return false;

        // Read GIF header
        GIFHeader header;
        if (fread(&header, sizeof(header), 1, file) != 1) {
            fclose(file);
            return false;
        }
        if (memcmp(header.signature, "GIF", 3) != 0) {
            fclose(file);
            return false;
        }

        // Read logical screen descriptor
        LogicalScreenDesc lsd;
        if (fread(&lsd, sizeof(lsd), 1, file) != 1) {
            fclose(file);
            return false;
        }
        m_width = lsd.width;
        m_height = lsd.height;

        // Global color table
        bool hasGlobalColorTable = (lsd.packed & 0x80) != 0;
        if (hasGlobalColorTable) {
            int colorTableSize = 1 << ((lsd.packed & 0x07) + 1);
            m_globalPalette.resize(colorTableSize);
            for (int i = 0; i < colorTableSize; ++i) {
                uint8_t rgb[3];
                if (fread(rgb, 3, 1, file) != 1) {
                    fclose(file);
                    return false;
                }
                m_globalPalette[i] = (rgb[0] << 16) | (rgb[1] << 8) | rgb[2];
            }
        }

        bool foundImage = false;
        while (!foundImage && !feof(file) && !ferror(file)) {
            uint8_t blockType;
            if (fread(&blockType, 1, 1, file) != 1) break;

            switch (blockType) {
                case 0x2C: { // Image Descriptor
                    ImageDesc imgDesc;
                    if (fread(&imgDesc, sizeof(imgDesc), 1, file) != 1) {
                        fclose(file);
                        return false;
                    }
                    bool hasLocalColorTable = (imgDesc.packed & 0x80) != 0;
                    if (hasLocalColorTable) {
                        int localSize = 1 << ((imgDesc.packed & 0x07) + 1);
                        fseek(file, localSize * 3, SEEK_CUR); // skip local color table
                    }
                    uint8_t lzwMinCodeSize;
                    if (fread(&lzwMinCodeSize, 1, 1, file) != 1) {
                        fclose(file);
                        return false;
                    }
                    std::vector<uint8_t> compressed;
                    while (true) {
                        uint8_t blockLen;
                        if (fread(&blockLen, 1, 1, file) != 1) {
                            fclose(file);
                            return false;
                        }
                        if (blockLen == 0) break;
                        std::vector<uint8_t> block(blockLen);
                        if (fread(block.data(), 1, blockLen, file) != blockLen) {
                            fclose(file);
                            return false;
                        }
                        compressed.insert(compressed.end(), block.begin(), block.end());
                    }
                    LZWDecoder decoder(lzwMinCodeSize);
                    m_indices = decoder.decode(compressed);
                    foundImage = true;
                    break;
                }
                case 0x21: { // Extension
                    uint8_t extLabel;
                    if (fread(&extLabel, 1, 1, file) != 1) {
                        fclose(file);
                        return false;
                    }
                    while (true) {
                        uint8_t subLen;
                        if (fread(&subLen, 1, 1, file) != 1) {
                            fclose(file);
                            return false;
                        }
                        if (subLen == 0) break;
                        fseek(file, subLen, SEEK_CUR);
                    }
                    break;
                }
                case 0x3B: // Trailer
                default:
                    break;
            }
        }

        fclose(file);

        if (!foundImage || m_indices.size() != static_cast<size_t>(m_width * m_height)) {
            return false;
        }
        return true;
    }

    int width() const { return m_width; }
    int height() const { return m_height; }

    // Write RGB24 data to an external buffer (must be at least width*height*3 bytes)
    void getRGB24(uint8_t* buffer) const {
        for (size_t i = 0; i < m_indices.size(); ++i) {
            uint32_t color = m_globalPalette[m_indices[i]];
            buffer[i*3]   = static_cast<uint8_t>(color >> 16);
            buffer[i*3+1] = static_cast<uint8_t>(color >> 8);
            buffer[i*3+2] = static_cast<uint8_t>(color);
        }
    }

    // Write RGB32 data to an external buffer (must be at least width*height*4 bytes)
    // Alpha channel set to 255 (opaque)
    void getRGB32(uint8_t* buffer) const {
        for (size_t i = 0; i < m_indices.size(); ++i) {
            uint32_t color = m_globalPalette[m_indices[i]];
            buffer[i*4]   = static_cast<uint8_t>(color >> 16);
            buffer[i*4+1] = static_cast<uint8_t>(color >> 8);
            buffer[i*4+2] = static_cast<uint8_t>(color);
            buffer[i*4+3] = 255;
        }
    }

private:
    int m_width = 0, m_height = 0;
    std::vector<uint32_t> m_globalPalette;
    std::vector<uint8_t> m_indices;
};

// ---------------------------------------------------------------------
// GIF Writer – using C stdio FILE*
// ---------------------------------------------------------------------
class GIFWriter {
public:
    // Write a GIF file from RGB24 data (3 bytes per pixel)
    bool write(const std::string& filename, int width, int height,
               const uint8_t* rgb24, bool isRGB24 = true) {
        if (!isRGB24) {
            // RGB32 input: convert to RGB24
            std::vector<uint8_t> rgb24data(width * height * 3);
            for (int i = 0; i < width * height; ++i) {
                rgb24data[i*3]   = rgb24[i*4];
                rgb24data[i*3+1] = rgb24[i*4+1];
                rgb24data[i*3+2] = rgb24[i*4+2];
            }
            return writeRGB24(filename, width, height, rgb24data.data());
        } else {
            return writeRGB24(filename, width, height, rgb24);
        }
    }

    // Explicit RGB32 write
    bool writeRGB32(const std::string& filename, int width, int height,
                    const uint8_t* rgb32) {
        std::vector<uint8_t> rgb24(width * height * 3);
        for (int i = 0; i < width * height; ++i) {
            rgb24[i*3]   = rgb32[i*4];
            rgb24[i*3+1] = rgb32[i*4+1];
            rgb24[i*3+2] = rgb32[i*4+2];
        }
        return writeRGB24(filename, width, height, rgb24.data());
    }

private:
    bool writeRGB24(const std::string& filename, int width, int height,
                    const uint8_t* rgb24) {
        // Quantize to 256 colors
        std::vector<uint32_t> palette;
        std::vector<uint8_t> indices;
        if (!ColorQuantizer::quantize(rgb24, width, height, palette, indices)) {
            return false;
        }

        // Pad palette to 256 entries
        while (palette.size() < 256) {
            palette.push_back(0x000000);
        }

        FILE* file = fopen(filename.c_str(), "wb");
        if (!file) return false;

        // Header
        GIFHeader header = {{'G','I','F'}, {'8','9','a'}};
        fwrite(&header, sizeof(header), 1, file);

        // Logical screen descriptor
        LogicalScreenDesc lsd;
        lsd.width = width;
        lsd.height = height;
        lsd.packed = 0x80 | (0x07 << 4) | 0x07; // global color table, 256 colors
        lsd.bgColorIndex = 0;
        lsd.pixelAspectRatio = 0;
        fwrite(&lsd, sizeof(lsd), 1, file);

        // Global color table (256 entries)
        for (uint32_t color : palette) {
            uint8_t rgb[3] = { static_cast<uint8_t>(color >> 16),
                               static_cast<uint8_t>(color >> 8),
                               static_cast<uint8_t>(color) };
            fwrite(rgb, 3, 1, file);
        }

        // Image separator
        uint8_t separator = 0x2C;
        fwrite(&separator, 1, 1, file);

        // Image descriptor
        ImageDesc imgDesc;
        imgDesc.left = 0;
        imgDesc.top = 0;
        imgDesc.width = width;
        imgDesc.height = height;
        imgDesc.packed = 0x00; // no local color table
        fwrite(&imgDesc, sizeof(imgDesc), 1, file);

        // LZW minimum code size (8 bits for 256 colors)
        uint8_t lzwMinCodeSize = 8;
        fwrite(&lzwMinCodeSize, 1, 1, file);

        // Encode indices
        LZWEncoder encoder(lzwMinCodeSize);
        std::vector<uint8_t> compressed = encoder.encode(indices);

        // Write sub‑blocks
        size_t pos = 0;
        while (pos < compressed.size()) {
            size_t chunk = std::min<size_t>(255, compressed.size() - pos);
            uint8_t blockLen = static_cast<uint8_t>(chunk);
            fwrite(&blockLen, 1, 1, file);
            fwrite(compressed.data() + pos, 1, chunk, file);
            pos += chunk;
        }
        uint8_t terminator = 0;
        fwrite(&terminator, 1, 1, file);

        // Trailer
        uint8_t trailer = 0x3B;
        fwrite(&trailer, 1, 1, file);

        fclose(file);
        return true;
    }
};
#if 0
// ---------------------------------------------------------------------
// Example usage
// ---------------------------------------------------------------------
int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Usage: %s <input.gif> <output.gif>\n", argv[0]);
        printf("Reads a GIF, converts to RGB24, then writes it back.\n");
        return 1;
    }

    GIFReader reader;
    if (!reader.load(argv[1])) {
        fprintf(stderr, "Failed to read %s\n", argv[1]);
        return 1;
    }

    int w = reader.width();
    int h = reader.height();
    printf("GIF loaded: %d x %d\n", w, h);

    std::vector<uint8_t> rgb24(w * h * 3);
    reader.getRGB24(rgb24.data());

    GIFWriter writer;
    if (!writer.write(argv[2], w, h, rgb24.data(), true)) {
        fprintf(stderr, "Failed to write %s\n", argv[2]);
        return 1;
    }

    printf("Successfully re‑encoded and saved to %s\n", argv[2]);
    return 0;
}
#endif
int GifWrite(const char* path, int width, int height, int channels, unsigned char* data)
{
	bool isRGBA = (channels == 4);
	GIFWriter writer;
	bool success = writer.write(path, width, height, data,isRGBA);
	return (success == true ? 0 : -1);
}
#if 0
static std::shared_ptr<unsigned char> gif_shared_buf = nullptr;
int GifRead(const char* path, int& width, int& height, int& channels, unsigned char*& data)
{
#if 0
	GIFReader reader;
	if (!reader.load(path)) {
		printf("load file %s failed \n",path);
		return -1;
	}
	width = reader.width();
	height = reader.height();
	if (channels == 0)
		channels = 3;
	int dataSize = width * height * channels;
	if (data == NULL)
    {
        data = (uint8_t*)malloc(dataSize);

        if (gif_shared_buf == nullptr)
        {
            gif_shared_buf = std::make_shared<unsigned char>(data, [](unsigned char* p) {
                free(p);
                });
        }
        else
        {
            gif_shared_buf.reset(data, [](unsigned char* p) {
                free(p);
                });
        }
	}
	if (channels == 3)
		reader.getRGB24(data);
	else if (channels == 4)
		reader.getRGB32(data);
	return (data ? 0 : -1);
#else
	unsigned char* img = stbi_load(path, &width, &height, &channels, 0);
	if (img == nullptr) {
		std::cerr << "Error: Failed to load image " << path << std::endl;
		return -1;
	}
	if (gif_shared_buf == nullptr)
	{
		gif_shared_buf = std::make_shared<unsigned char>(img, [](unsigned char* p) {
			stbi_image_free(p);
			});
	}
	else
	{
		gif_shared_buf.reset(img, [](unsigned char* p) {
			stbi_image_free(p);
			});
	}
	data = img;
	return 0;
#endif
}
#endif