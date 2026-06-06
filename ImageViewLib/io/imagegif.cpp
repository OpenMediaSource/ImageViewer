// ============================================================================
// imagegif.cpp — Standalone GIF89a Reader & Writer
// ============================================================================
//
// Self-contained GIF implementation: LZW codec, median-cut quantization,
// and full file I/O.  No external GIF library required.
//
// GIF File Structure (GIF89a):
//   [Header 6B] [Logical Screen Descriptor 7B] [Global Color Table opt.]
//   [Extension blocks...] [Image Descriptor 10B] [Local Color Table opt.]
//   [LZW Min Code Size 1B] [Sub-blocks... 0x00] [Trailer 0x3B]
//
// LZW in GIF:
//   - Codes start at (minCodeSize+1) bits, grow to 12 bits max.
//   - Clear Code (256): reset dictionary and code width.
//   - End Code (257): terminate data stream.
//   - Special case "code == nextCode": the GIF kludge where the decoder
//     reconstructs a string the encoder just added and immediately used.
//
// Color Quantization:
//   Median-Cut algorithm (Heckbert 1982) reduces 24-bit RGB to a 256-entry
//   palette by recursively splitting the RGB color space along its widest axis.
// ============================================================================

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <map>
#include <memory>

#include "log.h"
#include "imagedefines.h"
#include "imagegif.h"

// ============================================================================
// GIF Constants
// ============================================================================
const int GIF_CODE_START = 1 << 8;        // Clear code  = 256
const int GIF_CODE_END   = (1 << 8) + 1;  // End code    = 257
const int MAX_CODE_LEN   = 12;            // Max code width in bits

// ============================================================================
// GIF File Structures (packed for direct fread/fwrite)
// ============================================================================
#pragma pack(push, 1)
struct GIFHeader {
    char signature[3];   // "GIF"
    char version[3];     // "87a" or "89a"
};

struct LogicalScreenDesc {
    uint16_t width;              // Canvas width (little-endian)
    uint16_t height;             // Canvas height
    uint8_t  packed;             // [GCT flag|color res|sort|GCT size]
    uint8_t  bgColorIndex;       // Background color index
    uint8_t  pixelAspectRatio;   // 0 = square pixels
};

struct ImageDesc {
    uint16_t left;     // X offset within canvas
    uint16_t top;      // Y offset within canvas
    uint16_t width;    // Frame width
    uint16_t height;   // Frame height
    uint8_t  packed;   // [LCT flag|interlace|sort|reserved|LCT size]
};
#pragma pack(pop)

// ============================================================================
// LZWEncoder — GIF LZW Compression
// ============================================================================
//
// Implements GIF-variant LZW:
//   1. Emit Clear Code to start.
//   2. For each input index, extend current string. If not in dictionary,
//      emit code for current, add new string to dict, start fresh.
//   3. Emit End Code, flush remaining bits.
// Codes are packed LSB-first into bytes.
// ============================================================================
class LZWEncoder {
public:
    LZWEncoder(int initialCodeSize) : m_initialCodeSize(initialCodeSize) {
        m_nextCode  = GIF_CODE_END + 1;
        m_clearCode = GIF_CODE_START;
        m_endCode   = GIF_CODE_END;
        // Root entries: single bytes 0..2^codeSize-1
        for (int i = 0; i < (1 << initialCodeSize); ++i)
            m_dict[{static_cast<uint8_t>(i)}] = i;
        m_maxBits = MAX_CODE_LEN;
        m_curBits = initialCodeSize + 1;   // codes start at codeSize+1 bits
    }

    std::vector<uint8_t> encode(const std::vector<uint8_t>& indices) {
        std::vector<uint8_t> output;
        m_bitBuffer = 0;
        m_bitCount  = 0;

        writeCode(m_clearCode, output);     // mandatory Clear Code

        std::vector<uint8_t> current;
        for (size_t i = 0; i < indices.size(); ++i) {
            std::vector<uint8_t> next = current;
            next.push_back(indices[i]);

            auto it = m_dict.find(next);
            if (it != m_dict.end()) {
                current = next;
            } else {
                writeCode(getDictCode(current), output);
                if (m_nextCode < (1 << MAX_CODE_LEN)) {
                    m_dict[next] = m_nextCode++;
                }
                current = {indices[i]};
                // Grow code width when we exhaust the current bit range
                if (m_nextCode == (1 << m_curBits) && m_curBits < m_maxBits)
                    m_curBits++;
            }
        }
        if (!current.empty())
            writeCode(getDictCode(current), output);

        writeCode(m_endCode, output);       // mandatory End Code
        if (m_bitCount > 0)                 // flush partial byte
            output.push_back(static_cast<uint8_t>(m_bitBuffer));

        return output;
    }

private:
    int getDictCode(const std::vector<uint8_t>& seq) const {
        auto it = m_dict.find(seq);
        return (it != m_dict.end()) ? it->second : -1;
    }
    // Pack a variable-bit code LSB-first into the output byte stream
    void writeCode(int code, std::vector<uint8_t>& out) {
        m_bitBuffer |= (static_cast<uint32_t>(code) << m_bitCount);
        m_bitCount  += m_curBits;
        while (m_bitCount >= 8) {
            out.push_back(static_cast<uint8_t>(m_bitBuffer & 0xFF));
            m_bitBuffer >>= 8;
            m_bitCount  -= 8;
        }
    }

    int m_initialCodeSize, m_curBits, m_maxBits;
    int m_clearCode, m_endCode, m_nextCode;
    uint32_t m_bitBuffer;
    int m_bitCount;
    std::map<std::vector<uint8_t>, int> m_dict;  // seq -> code index (O(log n) lookup)
};

// ============================================================================
// LZWDecoder — GIF LZW Decompression
// ============================================================================
//
// Decodes a GIF LZW stream:
//   - Clear Code: reset dictionary, reset code width.
//   - End Code:   stop decoding.
//   - Normal code in dictionary: output entry, add (oldString + firstByte) to dict.
//   - code == nextCode (the "GIF kludge"): encoder just used a string it had
//     only just added.  Reconstruct as oldString + oldString[0].
// ============================================================================
class LZWDecoder {
public:
    LZWDecoder(int codeSize) : m_minCodeSize(codeSize) {
        m_clearCode = GIF_CODE_START;
        m_endCode   = GIF_CODE_END;
        initDict();
    }

    std::vector<uint8_t> decode(const std::vector<uint8_t>& compressed) {
        std::vector<uint8_t> output;
        m_bitBuffer = 0;
        m_bitCount  = 0;
        m_curBits   = m_minCodeSize + 1;
        m_nextCode  = m_endCode + 1;
        size_t pos  = 0;
        int oldCode = -1;

        while (true) {
            int code = readCode(compressed, pos);
            if (code < 0) break;

            if (code == m_clearCode) {
                initDict();
                m_curBits = m_minCodeSize + 1;
                oldCode   = -1;
                continue;
            }
            if (code == m_endCode) break;

            if (code < static_cast<int>(m_dict.size())) {
                // Code exists in dictionary — normal case
                std::vector<uint8_t> entry = m_dict[code];
                output.insert(output.end(), entry.begin(), entry.end());
                if (oldCode != -1) {
                    std::vector<uint8_t> newEntry = m_dict[oldCode];
                    newEntry.push_back(entry[0]);
                    if (m_nextCode < (1 << MAX_CODE_LEN)) {
                        m_dict.push_back(newEntry);
                        m_nextCode++;
                        if (m_nextCode == (1 << m_curBits) && m_curBits < MAX_CODE_LEN)
                            m_curBits++;
                    }
                }
                oldCode = code;
            } else if (code == m_nextCode) {
                // GIF kludge: code not yet in dictionary
                std::vector<uint8_t> entry = m_dict[oldCode];
                entry.push_back(entry[0]);
                output.insert(output.end(), entry.begin(), entry.end());
                if (m_nextCode < (1 << MAX_CODE_LEN)) {
                    m_dict.push_back(entry);
                    m_nextCode++;
                    if (m_nextCode == (1 << m_curBits) && m_curBits < MAX_CODE_LEN)
                        m_curBits++;
                }
                oldCode = code;
            } else {
                break;  // invalid code — corrupt data
            }
        }
        return output;
    }

private:
    void initDict() {
        m_dict.clear();
        for (int i = 0; i < (1 << m_minCodeSize); ++i)
            m_dict.push_back({static_cast<uint8_t>(i)});
        m_dict.push_back({});  // Clear Code placeholder
        m_dict.push_back({});  // End Code placeholder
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
        m_bitCount  -= m_curBits;
        return code;
    }

    int m_minCodeSize, m_curBits, m_clearCode, m_endCode, m_nextCode;
    uint32_t m_bitBuffer;
    int m_bitCount;
    std::vector<std::vector<uint8_t>> m_dict;
};

// ============================================================================
// ColorQuantizer — Median-Cut Palette Reduction
// ============================================================================
//
// Reduces 24-bit RGB to ≤256 colors:
//   1. Build histogram of unique colors.
//   2. If ≤256 unique colors, use them directly.
//   3. Otherwise, treat colors as a 3D RGB box. Recursively split along the
//      axis with the largest range (R/G/B), sorting and cutting at the median.
//   4. Map each source pixel to the nearest palette entry by Euclidean distance.
// ============================================================================
struct RGBColor {
    uint8_t r, g, b;
    bool operator==(const RGBColor& o) const { return r==o.r && g==o.g && b==o.b; }
    bool operator<(const RGBColor& o) const {
        if (r != o.r) return r < o.r;
        if (g != o.g) return g < o.g;
        return b < o.b;
    }
};

class ColorQuantizer {
public:
    static bool quantize(const uint8_t* rgb24, int width, int height,
                         std::vector<uint32_t>& palette,
                         std::vector<uint8_t>& indices) {
        // Step 1: build color frequency histogram
        std::map<RGBColor, int> colorMap;
        int numPixels = width * height;
        for (int i = 0; i < numPixels; ++i) {
            RGBColor c{rgb24[i*3], rgb24[i*3+1], rgb24[i*3+2]};
            colorMap[c]++;
        }

        std::vector<std::pair<RGBColor, int>> colors(colorMap.begin(), colorMap.end());

        // Step 2: ≤256 colors → direct mapping
        if (colors.size() <= 256) {
            palette.clear();
            indices.resize(numPixels);
            // Build a separate color→index lookup (preserves frequency counts)
            std::map<RGBColor, int> colorToIndex;
            for (size_t k = 0; k < colors.size(); ++k) {
                palette.push_back((colors[k].first.r << 16) |
                                  (colors[k].first.g << 8) |
                                  colors[k].first.b);
                colorToIndex[colors[k].first] = static_cast<int>(k);
            }
            for (int i = 0; i < numPixels; ++i) {
                RGBColor c{rgb24[i*3], rgb24[i*3+1], rgb24[i*3+2]};
                indices[i] = static_cast<uint8_t>(colorToIndex[c]);
            }
            return true;
        }

        // Step 3: median-cut → 256 palette entries
        std::vector<RGBColor> colorList;
        for (auto& kv : colorMap) colorList.push_back(kv.first);

        std::vector<RGBColor> paletteColors;
        medianCut(colorList, 0, colorList.size(), 256, paletteColors);

        palette.clear();
        for (auto& c : paletteColors)
            palette.push_back((c.r << 16) | (c.g << 8) | c.b);

        // Step 4: map each pixel to nearest palette entry
        indices.resize(numPixels);
        for (int i = 0; i < numPixels; ++i) {
            RGBColor c{rgb24[i*3], rgb24[i*3+1], rgb24[i*3+2]};
            int best = 0, bestDist = 256 * 256 * 3;
            for (size_t j = 0; j < paletteColors.size(); ++j) {
                int dr = c.r - paletteColors[j].r;
                int dg = c.g - paletteColors[j].g;
                int db = c.b - paletteColors[j].b;
                int dist = dr*dr + dg*dg + db*db;
                if (dist < bestDist) { bestDist = dist; best = static_cast<int>(j); }
            }
            indices[i] = static_cast<uint8_t>(best);
        }
        return true;
    }

private:
    static void medianCut(std::vector<RGBColor>& colors, int start, int end,
                          int target, std::vector<RGBColor>& result) {
        if (result.size() >= static_cast<size_t>(target)) return;
        if (end - start <= 1) {
            if (result.size() < static_cast<size_t>(target))
                result.push_back(colors[start]);
            return;
        }
        // Find axis with largest range
        uint8_t minR=255,maxR=0, minG=255,maxG=0, minB=255,maxB=0;
        for (int i = start; i < end; ++i) {
            if (colors[i].r < minR) minR = colors[i].r;
            if (colors[i].r > maxR) maxR = colors[i].r;
            if (colors[i].g < minG) minG = colors[i].g;
            if (colors[i].g > maxG) maxG = colors[i].g;
            if (colors[i].b < minB) minB = colors[i].b;
            if (colors[i].b > maxB) maxB = colors[i].b;
        }
        int rangeR = maxR - minR, rangeG = maxG - minG, rangeB = maxB - minB;
        int axis = 0, range = rangeR;
        if (rangeG > range) { axis = 1; range = rangeG; }
        if (rangeB > range) { axis = 2; range = rangeB; }

        // Sort along chosen axis and split at median
        if (axis == 0)
            std::sort(colors.begin()+start, colors.begin()+end,
                      [](auto& a, auto& b) { return a.r < b.r; });
        else if (axis == 1)
            std::sort(colors.begin()+start, colors.begin()+end,
                      [](auto& a, auto& b) { return a.g < b.g; });
        else
            std::sort(colors.begin()+start, colors.begin()+end,
                      [](auto& a, auto& b) { return a.b < b.b; });

        int median = (start + end) / 2;
        medianCut(colors, start, median, target, result);
        medianCut(colors, median, end, target, result);
    }
};

// ============================================================================
// GIFReader — Multi-frame GIF decoder
// ============================================================================
//
// load()  scans the file, records every frame's offset + GCE delay, and
//         stores the global palette / canvas size.  No pixel decoding yet.
// decodeFrame()  seeks to the stored offset and LZW-decodes on demand.
//
// Parses GIF87a/GIF89a: header, LSD, global/local color tables, skips
// extensions (0x21), decodes Image Descriptors (0x2C) via LZW decompression.
// ============================================================================
class GIFReader {
public:
    struct FrameInfo {
        long offset;          // file offset of Image Descriptor (0x2C)
        int  delayMs;         // Graphic Control Extension delay (0 = none)
        int  width, height;   // frame dimensions
        int  left, top;       // frame offset within canvas
        bool hasLocalPalette;
    };

    bool load(const std::string& filename) {
        m_fileName = filename;
        FILE* file = fopen(filename.c_str(), "rb");
        if (!file) {
            LOGE("GIFReader: cannot open %s", filename.c_str());
            return false;
        }

        GIFHeader header;
        if (fread(&header, sizeof(header), 1, file) != 1 ||
            memcmp(header.signature, "GIF", 3) != 0) {
            LOGE("GIFReader: invalid GIF signature");
            fclose(file); return false;
        }

        LogicalScreenDesc lsd;
        if (fread(&lsd, sizeof(lsd), 1, file) != 1) {
            fclose(file); return false;
        }
        m_width  = lsd.width;
        m_height = lsd.height;

        if (lsd.packed & 0x80) {
            int sz = 1 << ((lsd.packed & 0x07) + 1);
            m_globalPalette.resize(sz);
            for (int i = 0; i < sz; ++i) {
                uint8_t rgb[3];
                if (fread(rgb, 3, 1, file) != 1) { fclose(file); return false; }
                m_globalPalette[i] = (rgb[0] << 16) | (rgb[1] << 8) | rgb[2];
            }
        }

        // --- Scan ALL blocks, recording frame offsets and delays ---
        int  pendingDelay = 0;
        bool done = false;
        while (!done && !feof(file) && !ferror(file)) {
            uint8_t blockType;
            if (fread(&blockType, 1, 1, file) != 1) break;

            if (blockType == 0x2C) {
                // Record frame info BEFORE reading data
                long frameOffset = ftell(file) - 1;  // back to 0x2C
                FrameInfo fi;
                fi.offset          = frameOffset;
                fi.delayMs         = pendingDelay;
                fi.hasLocalPalette = false;
                fi.width  = m_width;
                fi.height = m_height;
                fi.left = fi.top = 0;
                pendingDelay = 0;

                // Read Image Descriptor to get per-frame dimensions
                ImageDesc imgDesc;
                if (fread(&imgDesc, sizeof(imgDesc), 1, file) != 1)
                    { fclose(file); return false; }
                fi.width  = imgDesc.width;
                fi.height = imgDesc.height;
                fi.left   = imgDesc.left;
                fi.top    = imgDesc.top;
                fi.hasLocalPalette = (imgDesc.packed & 0x80) != 0;
                m_frames.push_back(fi);

                // Skip local color table + LZW data
                if (imgDesc.packed & 0x80)
                    fseek(file, (1 << ((imgDesc.packed & 0x07) + 1)) * 3, SEEK_CUR);

                uint8_t lzwMinCodeSize;
                if (fread(&lzwMinCodeSize, 1, 1, file) != 1)
                    { fclose(file); return false; }

                // Skip LZW sub-blocks
                while (true) {
                    uint8_t blockLen;
                    if (fread(&blockLen, 1, 1, file) != 1) { fclose(file); return false; }
                    if (blockLen == 0) break;
                    fseek(file, blockLen, SEEK_CUR);
                }
            } else if (blockType == 0x21) {
                // Extension block — check for Graphic Control (0xF9)
                uint8_t extLabel;
                if (fread(&extLabel, 1, 1, file) != 1) { fclose(file); return false; }
                if (extLabel == 0xF9) {
                    uint8_t gce[4];
                    if (fread(gce, 4, 1, file) != 1) { fclose(file); return false; }
                    pendingDelay = gce[1] | (gce[2] << 8);  // delay in 1/100 s → ms
                    pendingDelay *= 10;
                }
                // Skip rest of this extension's sub-blocks
                while (true) {
                    uint8_t subLen;
                    if (fread(&subLen, 1, 1, file) != 1) { fclose(file); return false; }
                    if (subLen == 0) break;
                    fseek(file, subLen, SEEK_CUR);
                }
            } else if (blockType == 0x3B) {
                done = true;  // Trailer
            }
        }
        fclose(file);

        if (m_frames.empty()) {
            LOGE("GIFReader: no frames found in %s", filename.c_str());
            return false;
        }
        return true;
    }

    int width()  const { return m_width; }
    int height() const { return m_height; }
    int frameCount() const { return (int)m_frames.size(); }
    int frameDelay(int index) const {
        if (index < 0 || index >= (int)m_frames.size()) return 0;
        return m_frames[index].delayMs;
    }

    bool decodeFrame(int index, std::vector<uint8_t>& indices,
                     std::vector<uint32_t>& palette, int& fw, int& fh) {
        if (index < 0 || index >= (int)m_frames.size()) return false;

        const FrameInfo& fi = m_frames[index];
        fw = fi.width; fh = fi.height;

        FILE* file = fopen(m_fileName.c_str(), "rb");
        if (!file) return false;
        fseek(file, fi.offset, SEEK_SET);

        uint8_t blockType;
        if (fread(&blockType, 1, 1, file) != 1 || blockType != 0x2C)
            { fclose(file); return false; }

        ImageDesc imgDesc;
        if (fread(&imgDesc, sizeof(imgDesc), 1, file) != 1)
            { fclose(file); return false; }

        // Use local palette if present, otherwise global
        palette = m_globalPalette;
        if (imgDesc.packed & 0x80) {
            int sz = 1 << ((imgDesc.packed & 0x07) + 1);
            palette.resize(sz);
            for (int i = 0; i < sz; ++i) {
                uint8_t rgb[3];
                if (fread(rgb, 3, 1, file) != 1) { fclose(file); return false; }
                palette[i] = (rgb[0] << 16) | (rgb[1] << 8) | rgb[2];
            }
        }

        uint8_t lzwMinCodeSize;
        if (fread(&lzwMinCodeSize, 1, 1, file) != 1)
            { fclose(file); return false; }

        std::vector<uint8_t> compressed;
        while (true) {
            uint8_t blockLen;
            if (fread(&blockLen, 1, 1, file) != 1) { fclose(file); return false; }
            if (blockLen == 0) break;
            size_t oldSize = compressed.size();
            compressed.resize(oldSize + blockLen);
            if (fread(compressed.data() + oldSize, 1, blockLen, file) != blockLen)
                { fclose(file); return false; }
        }
        fclose(file);

        LZWDecoder decoder(lzwMinCodeSize);
        indices = decoder.decode(compressed);
        return !indices.empty();
    }

private:
    std::string m_fileName;
    int m_width = 0, m_height = 0;
    std::vector<uint32_t> m_globalPalette;
    std::vector<FrameInfo> m_frames;
};

// ============================================================================
// GIFWriter — Encode raw pixels to a GIF89a file
// ============================================================================
//
// Pipeline: RGB24 → median-cut quantize → LZW encode → write sub-blocks.
// Writes: Header, LSD with GCT, Image Descriptor, LZW data, Trailer.
// ============================================================================
class GIFWriter {
public:
    // Write RGB24 (isRGB24=true) or RGBA (isRGB24=false) data
    bool write(const std::string& filename, int width, int height,
               const uint8_t* data, bool isRGB24 = true) {
        if (!isRGB24) {
            std::vector<uint8_t> rgb(width * height * 3);
            for (int i = 0; i < width * height; ++i) {
                rgb[i*3] = data[i*4]; rgb[i*3+1] = data[i*4+1]; rgb[i*3+2] = data[i*4+2];
            }
            return writeRGB24(filename, width, height, rgb.data());
        }
        return writeRGB24(filename, width, height, data);
    }

private:
    bool writeRGB24(const std::string& filename, int width, int height,
                    const uint8_t* rgb24) {
        // Quantize
        std::vector<uint32_t> palette;
        std::vector<uint8_t> indices;
        if (!ColorQuantizer::quantize(rgb24, width, height, palette, indices))
            return false;
        while (palette.size() < 256) palette.push_back(0x000000);

        FILE* file = fopen(filename.c_str(), "wb");
        if (!file) { LOGE("GIFWriter: cannot create %s", filename.c_str()); return false; }

        // Header "GIF89a"
        GIFHeader hdr{{'G','I','F'},{'8','9','a'}};
        fwrite(&hdr, sizeof(hdr), 1, file);

        // Logical Screen Descriptor (global color table, 256 colors)
        LogicalScreenDesc lsd;
        lsd.width  = static_cast<uint16_t>(width);
        lsd.height = static_cast<uint16_t>(height);
        lsd.packed = 0x80 | (0x07 << 4) | 0x07;  // GCT present, 8bpc, size=256
        lsd.bgColorIndex = 0;
        lsd.pixelAspectRatio = 0;
        fwrite(&lsd, sizeof(lsd), 1, file);

        // Global Color Table: 256 × 3 bytes RGB
        for (uint32_t c : palette) {
            uint8_t rgb[3] = {uint8_t(c>>16), uint8_t(c>>8), uint8_t(c)};
            fwrite(rgb, 3, 1, file);
        }

        // Image Separator + Image Descriptor (no local color table)
        uint8_t sep = 0x2C; fwrite(&sep, 1, 1, file);
        ImageDesc img{0,0,uint16_t(width),uint16_t(height),0x00};
        fwrite(&img, sizeof(img), 1, file);

        // LZW encode
        uint8_t lzwMinCodeSize = 8; fwrite(&lzwMinCodeSize, 1, 1, file);
        LZWEncoder encoder(lzwMinCodeSize);
        std::vector<uint8_t> compressed = encoder.encode(indices);

        // Sub-blocks (max 255 bytes each)
        for (size_t pos = 0; pos < compressed.size(); ) {
            size_t chunk = std::min<size_t>(255, compressed.size() - pos);
            uint8_t len = static_cast<uint8_t>(chunk);
            fwrite(&len, 1, 1, file);
            fwrite(compressed.data() + pos, 1, chunk, file);
            pos += chunk;
        }
        uint8_t term = 0; fwrite(&term, 1, 1, file);  // block terminator

        // Trailer
        uint8_t trailer = 0x3B; fwrite(&trailer, 1, 1, file);
        fclose(file);
        return true;
    }
};

// ============================================================================
// Internal helpers
// ============================================================================

// Convert palette-indexed pixel data to interleaved RGB/RGBA output.
// Caller must ensure `data` has room for `width * height * channels` bytes.
static void fillPixelBuffer(const std::vector<uint8_t>& indices,
                            const std::vector<uint32_t>& palette,
                            int width, int height, int channels,
                            unsigned char* data) {
    size_t numPixels = static_cast<size_t>(width) * height;
    size_t count = (indices.size() < numPixels) ? indices.size() : numPixels;
    if (channels == 3) {
        for (size_t i = 0; i < count; ++i) {
            uint32_t c = palette[indices[i]];
            data[i * 3]     = static_cast<unsigned char>(c >> 16);
            data[i * 3 + 1] = static_cast<unsigned char>(c >> 8);
            data[i * 3 + 2] = static_cast<unsigned char>(c);
        }
    } else {
        for (size_t i = 0; i < count; ++i) {
            uint32_t c = palette[indices[i]];
            data[i * 4]     = static_cast<unsigned char>(c >> 16);
            data[i * 4 + 1] = static_cast<unsigned char>(c >> 8);
            data[i * 4 + 2] = static_cast<unsigned char>(c);
            data[i * 4 + 3] = 255;
        }
    }
}

// ============================================================================
// GifSession — Read handle (bundles GIF reader + buffer ownership)
// ============================================================================

struct GifSession {
    GIFReader reader;
    std::vector<std::shared_ptr<unsigned char>> frameBufs; // buffers from GifDecodeFrame

    ~GifSession() { frameBufs.clear(); }
};

// ============================================================================
// GifWriteCtxImpl — Write context (bundles FILE* + canvas)
// ============================================================================

struct GifWriteCtxImpl {
    FILE* file;
    int width, height;
    std::string path;  // for error messages
};

// ============================================================================
// Public API — Read
// ============================================================================

GifHandle GifLoad(const char* path)
{
    if (!path) { LOGE("GifLoad: null path"); return NULL; }

    GifSession* session = new (std::nothrow) GifSession();
    if (!session) return NULL;

    if (!session->reader.load(path)) {
        LOGE("GifLoad: failed to open %s", path);
        delete session;
        return NULL;
    }
    return static_cast<GifHandle>(session);
}

void GifUnload(GifHandle handle)
{
    if (handle) {
        GifSession* session = static_cast<GifSession*>(handle);
        delete session;
    }
}

int GifDecodeFrame(GifHandle handle, int index, unsigned char*& data,
                   int& width, int& height, int& channels)
{
    if (!handle) {
        LOGE("GifDecodeFrame: null handle");
        return IMAGE_ERROR_NULL_POINTER;
    }
    GifSession* session = static_cast<GifSession*>(handle);

    if (channels == 0) channels = 3;

    std::vector<uint8_t> indices;
    std::vector<uint32_t> palette;
    int fw, fh;

    if (!session->reader.decodeFrame(index, indices, palette, fw, fh)) {
        LOGE("GifDecodeFrame: failed to decode frame %d", index);
        return IMAGE_ERROR_FILE_READ_FAILED;
    }

    width  = fw;
    height = fh;

    int dataSize = width * height * channels;
    unsigned char* buf = static_cast<unsigned char*>(malloc(dataSize));
    if (!buf) return IMAGE_ERROR_OUT_OF_MEMORY;

    fillPixelBuffer(indices, palette, width, height, channels, buf);

    // Track buffer ownership — auto-frees old buffer for same index
    if (static_cast<size_t>(index) >= session->frameBufs.size())
        session->frameBufs.resize(index + 1);
    session->frameBufs[index] = std::shared_ptr<unsigned char>(buf, free);

    data = buf;
    return IMAGE_ERROR_OK;
}

int GifGetFrameCount(GifHandle handle)
{
    if (!handle) return 0;
    GifSession* session = static_cast<GifSession*>(handle);
    return session->reader.frameCount();
}

int GifGetFrameDelay(GifHandle handle, int index)
{
    if (!handle) return 0;
    GifSession* session = static_cast<GifSession*>(handle);
    return session->reader.frameDelay(index);
}

int GifGetWidth(GifHandle handle)
{
    if (!handle) return 0;
    GifSession* session = static_cast<GifSession*>(handle);
    return session->reader.width();
}

int GifGetHeight(GifHandle handle)
{
    if (!handle) return 0;
    GifSession* session = static_cast<GifSession*>(handle);
    return session->reader.height();
}

// ============================================================================
// Public API — Write
// ============================================================================

GifWriteCtx GifBeginWrite(const char* path, int width, int height)
{
    if (!path)  { LOGE("GifBeginWrite: null path"); return NULL; }
    if (width <= 0 || height <= 0) {
        LOGE("GifBeginWrite: invalid size %dx%d", width, height);
        return NULL;
    }

    FILE* file = fopen(path, "wb");
    if (!file) {
        LOGE("GifBeginWrite: cannot create %s", path);
        return NULL;
    }

    // Write header "GIF89a"
    GIFHeader hdr{{'G','I','F'},{'8','9','a'}};
    fwrite(&hdr, sizeof(hdr), 1, file);

    // Write Logical Screen Descriptor (global color table, 256 colors)
    LogicalScreenDesc lsd;
    lsd.width  = static_cast<uint16_t>(width);
    lsd.height = static_cast<uint16_t>(height);
    lsd.packed = 0x80 | (0x07 << 4) | 0x07;  // GCT present, 8bpc, size=256
    lsd.bgColorIndex = 0;
    lsd.pixelAspectRatio = 0;
    fwrite(&lsd, sizeof(lsd), 1, file);

    // Write global color table (256 × 3 bytes) — filled with black.
    // Each frame uses its own local palette, so the global table is a fallback.
    uint8_t black[3] = {0, 0, 0};
    for (int i = 0; i < 256; ++i)
        fwrite(black, 3, 1, file);

    GifWriteCtxImpl* ctx = new (std::nothrow) GifWriteCtxImpl();
    if (!ctx) { fclose(file); return NULL; }
    ctx->file   = file;
    ctx->width  = width;
    ctx->height = height;
    ctx->path   = path;
    return static_cast<GifWriteCtx>(ctx);
}

int GifAddFrame(GifWriteCtx handle, unsigned char* data,
                int width, int height, int channels, int delayMs)
{
    if (!handle) { LOGE("GifAddFrame: null ctx"); return IMAGE_ERROR_NULL_POINTER; }
    if (!data)   { LOGE("GifAddFrame: null data"); return IMAGE_ERROR_NULL_POINTER; }
    if (width <= 0 || height <= 0) {
        LOGE("GifAddFrame: invalid size %dx%d", width, height);
        return IMAGE_ERROR_INVALID_SIZE;
    }
    if (channels != 3 && channels != 4) {
        LOGE("GifAddFrame: unsupported channels %d (need 3 or 4)", channels);
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;
    }

    GifWriteCtxImpl* ctx = static_cast<GifWriteCtxImpl*>(handle);
    FILE* file = ctx->file;

    // Convert RGBA → RGB24 if needed
    std::vector<uint8_t> rgb24;
    const uint8_t* src = data;
    if (channels == 4) {
        rgb24.resize(width * height * 3);
        for (int i = 0; i < width * height; ++i) {
            rgb24[i*3]   = data[i*4];
            rgb24[i*3+1] = data[i*4+1];
            rgb24[i*3+2] = data[i*4+2];
        }
        src = rgb24.data();
    }

    // Quantize
    std::vector<uint32_t> palette;
    std::vector<uint8_t> indices;
    if (!ColorQuantizer::quantize(src, width, height, palette, indices))
        return IMAGE_ERROR_FORMAT_NOT_SUPPORTED;

    // Pad palette to a power-of-two size
    int palSize = 2;
    while (palSize < static_cast<int>(palette.size()) && palSize <= 256)
        palSize <<= 1;
    while (static_cast<int>(palette.size()) < palSize)
        palette.push_back(0x000000);

    // Graphic Control Extension (if delay > 0)
    if (delayMs > 0) {
        uint16_t delayCs = static_cast<uint16_t>(delayMs / 10);  // ms → 1/100 s
        if (delayCs < 2) delayCs = 2;  // GIF minimum
        uint8_t gce[8] = {
            0x21, 0xF9, 0x04,        // Extension introducer, GCE label, block size
            0x04,                      // packed: disposal method 1 (restore to bg)
            static_cast<uint8_t>(delayCs & 0xFF),
            static_cast<uint8_t>(delayCs >> 8),
            0x00,                      // transparent color index (none)
            0x00                       // block terminator
        };
        fwrite(gce, 8, 1, file);
    }

    // Image Separator + Image Descriptor (with local color table)
    uint8_t sep = 0x2C; fwrite(&sep, 1, 1, file);

    int lctSizeBits = 0;
    int temp = palSize;
    while (temp > 2) { temp >>= 1; lctSizeBits++; }

    ImageDesc imgDesc;
    imgDesc.left   = 0;
    imgDesc.top    = 0;
    imgDesc.width  = static_cast<uint16_t>(width);
    imgDesc.height = static_cast<uint16_t>(height);
    imgDesc.packed = 0x80 | static_cast<uint8_t>(lctSizeBits);  // LCT present
    fwrite(&imgDesc, sizeof(imgDesc), 1, file);

    // Local Color Table
    for (size_t i = 0; i < static_cast<size_t>(palSize); ++i) {
        uint32_t c = palette[i];
        uint8_t rgb[3] = {uint8_t(c>>16), uint8_t(c>>8), uint8_t(c)};
        fwrite(rgb, 3, 1, file);
    }

    // LZW encode
    uint8_t lzwMinCodeSize = 8; fwrite(&lzwMinCodeSize, 1, 1, file);
    LZWEncoder encoder(lzwMinCodeSize);
    std::vector<uint8_t> compressed = encoder.encode(indices);

    // Sub-blocks (max 255 bytes each)
    for (size_t pos = 0; pos < compressed.size(); ) {
        size_t chunk = (compressed.size() - pos < 255) ? (compressed.size() - pos) : 255;
        uint8_t len = static_cast<uint8_t>(chunk);
        fwrite(&len, 1, 1, file);
        fwrite(compressed.data() + pos, 1, chunk, file);
        pos += chunk;
    }
    uint8_t term = 0; fwrite(&term, 1, 1, file);  // block terminator

    return IMAGE_ERROR_OK;
}

int GifEndWrite(GifWriteCtx handle)
{
    if (!handle) {
        LOGE("GifEndWrite: null ctx");
        return IMAGE_ERROR_NULL_POINTER;
    }
    GifWriteCtxImpl* ctx = static_cast<GifWriteCtxImpl*>(handle);

    // Trailer
    uint8_t trailer = 0x3B;
    fwrite(&trailer, 1, 1, ctx->file);
    fclose(ctx->file);

    delete ctx;
    return IMAGE_ERROR_OK;
}
