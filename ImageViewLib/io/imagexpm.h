#ifndef _IMAGE_XXM_H_
#define _IMAGE_XXM_H_
#include <fstream>
#include <sstream>
#include <regex>
#include <iomanip>
#include <algorithm>
#include <regex>
#include <unordered_map>
#include <map>

/**
 * Read an XBM (X BitMap) file.
 * XBM is a C header containing #define for width/height and a static array of bits.
 * The pixel data is 1-bit per pixel, stored as 0 (white) or 255 (black) in the output.
 *
 * @param filename  Input XBM file path
 * @param width     Output image width in pixels
 * @param height    Output image height in pixels
 * @param channels  Output number of channels (always 1 for XBM)
 * @param pixels    Output pointer to allocated pixel buffer (caller must free with delete[])
 * @return          true on success, false on error
 */
static bool XbmRead(const std::string& filename,
                    int& width,
                    int& height,
                    int& channels,
                    unsigned char*& pixels) {
    // Open file
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open())
        return false;

    // Read entire file into a string for fast processing
    std::string content((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());
    file.close();

    // 1. Extract width and height from #define macros
    width = 0;
    height = 0;
    const char* data = content.c_str();
    size_t len = content.length();

    // Helper: find a macro and parse its integer value
    auto parseMacro = [&](const char* macroName) -> int {
        std::string pattern = "#define";
        size_t pos = 0;
        while ((pos = content.find(pattern, pos)) != std::string::npos) {
            // Look for the macro name after #define
            size_t nameStart = pos + pattern.length();
            while (nameStart < len && std::isspace(static_cast<unsigned char>(content[nameStart])))
                ++nameStart;
            if (nameStart >= len) break;
            size_t nameEnd = nameStart;
            while (nameEnd < len && (std::isalnum(static_cast<unsigned char>(content[nameEnd])) || content[nameEnd] == '_'))
                ++nameEnd;
            std::string macro = content.substr(nameStart, nameEnd - nameStart);
            // Check if macro ends with the requested name (e.g., "_width")
            if (macro.length() >= strlen(macroName) &&
                macro.substr(macro.length() - strlen(macroName)) == macroName) {
                // Find the value (integer)
                size_t valStart = nameEnd;
                while (valStart < len && std::isspace(static_cast<unsigned char>(content[valStart])))
                    ++valStart;
                if (valStart >= len) break;
                // Value may be decimal or hex (0x...)
                char* end;
                long val = strtol(content.c_str() + valStart, &end, 0);
                if (end > content.c_str() + valStart)
                    return static_cast<int>(val);
            }
            pos = nameEnd;
        }
        return 0;
    };

    width = parseMacro("_width");
    height = parseMacro("_height");
    const int64_t MAX_DIMENSION = 8192;
    const int64_t w64 = static_cast<int64_t>(width);
    const int64_t h64 = static_cast<int64_t>(height);
    if (w64 <= 0 || h64 <= 0 || w64 > MAX_DIMENSION || h64 > MAX_DIMENSION)
        return false;

    // 2. Locate the bit array inside braces { ... }
    // Scan past C/C++ comments first, so a '{' inside a banner comment
    // cannot misplace the start of the array.
    size_t braceStart = 0;
    {
        bool inBlock = false, inLine = false;
        while (braceStart < len) {
            char c = data[braceStart];
            if (inBlock) {
                if (c == '*' && braceStart + 1 < len && data[braceStart + 1] == '/') { inBlock = false; ++braceStart; }
            } else if (inLine) {
                if (c == '\n') inLine = false;
            } else if (c == '/' && braceStart + 1 < len && data[braceStart + 1] == '*') {
                inBlock = true; ++braceStart;
            } else if (c == '/' && braceStart + 1 < len && data[braceStart + 1] == '/') {
                inLine = true; ++braceStart;
            } else if (c == '{') {
                break;
            }
            ++braceStart;
        }
    }
    if (braceStart >= len)
        return false;
    size_t braceEnd = content.find('}', braceStart);
    if (braceEnd == std::string::npos)
        return false;

    // Extract the array content between braces
    std::string arrayData = content.substr(braceStart + 1, braceEnd - braceStart - 1);

    // 3. Parse all hex bytes (0xXX or just XX) from the array content
    std::vector<uint8_t> bytes;
    bytes.reserve((width + 7) / 8 * height);

    // Manual scanning for performance
    size_t pos = 0;
    while (pos < arrayData.length()) {
        // Skip non-hex characters (spaces, commas, newlines)
        while (pos < arrayData.length() &&
               !std::isxdigit(static_cast<unsigned char>(arrayData[pos])))
            ++pos;
        if (pos >= arrayData.length()) break;

        // Parse a hexadecimal number (up to 0x prefix)
        char* end;
        unsigned long val = strtoul(arrayData.c_str() + pos, &end, 16);
        if (end == arrayData.c_str() + pos)
            break; // no number found
        bytes.push_back(static_cast<uint8_t>(val));
        pos = end - arrayData.c_str();
    }

    // Validate size: bytes must equal (width+7)/8 * height
    int bytesPerRow = (width + 7) / 8;
    int expectedBytes = bytesPerRow * height;
    if (bytes.size() < static_cast<size_t>(expectedBytes))
        return false; // incomplete data

    // 4. Expand bits to 8-bit grayscale (0 = white, 255 = black)
    channels = 1;
    bool localBufOwner = (pixels == nullptr);
    if (localBufOwner)
    {
        const int64_t MAX_DIMENSION = 8192;
        const int64_t w64 = static_cast<int64_t>(width);
        const int64_t h64 = static_cast<int64_t>(height);
        int64_t allocSize64 = w64 * h64;
        // Compare as unsigned: casting SIZE_MAX (2^64-1) to int64_t yields
        // -1 on 64-bit builds, which made this guard reject EVERY allocation
        // and silently broke all XBM loading (same pitfall as imagegif.cpp).
        if (allocSize64 <= 0 ||
            static_cast<uint64_t>(allocSize64) > static_cast<uint64_t>(SIZE_MAX))
            return false;

        size_t allocSize = static_cast<size_t>(allocSize64);
        pixels = (unsigned char*)malloc(allocSize);
        if (!pixels) return false;
    }

    for (int y = 0; y < height; ++y) {
        const uint8_t* row = bytes.data() + y * bytesPerRow;
        for (int x = 0; x < width; ++x) {
            int byteIdx = x / 8;
            // XBM spec: the leftmost pixel of each row is the
            // LEAST-significant bit of the byte; bit 1 = black.
            int bit = (row[byteIdx] >> (x % 8)) & 1;
            pixels[y * width + x] = bit ? 255 : 0;
        }
    }

    // Transfer ownership on success -- the caller gets a raw pointer while
    // xbmBuf guarantees lifetime until the next XbmRead or exit.
    static std::shared_ptr<unsigned char> xbmBuf = nullptr;
    if (localBufOwner)
        xbmBuf = std::shared_ptr<unsigned char>(pixels, free);
    return true;
}

static bool XbmWrite(const std::string& filename,
    int width,
    int height,
    unsigned char* pixels) {
    std::ofstream file(filename);
    if (!file.is_open()) return false;

    size_t dotPos = filename.rfind('.');
    std::string varName = (dotPos == std::string::npos) ? filename : filename.substr(0, dotPos);
    std::regex invalidChars("[^a-zA-Z0-9_]");
    varName = std::regex_replace(varName, invalidChars, "_");

    file << "#define " << varName << "_width " << width << "\n";
    file << "#define " << varName << "_height " << height << "\n";
    file << "static unsigned char " << varName << "_bits[] = {";

    int bytesPerRow = (width + 7) / 8;
    for (int row = 0; row < height; ++row) {
        for (int col = 0; col < bytesPerRow; ++col) {
            uint8_t byteVal = 0;
            int startBit = col * 8;
            for (int bit = 0; bit < 8; ++bit) {
                int pixelIdx = row * width + startBit + bit;
                if (pixelIdx < width * height && pixels[pixelIdx])
                    byteVal |= (1 << bit);  // LSB-first per the XBM spec
            }
            // Emit exactly one comma before every byte except the very
            // first: the row separator below already ends with a comma, so
            // col 0 of rows > 0 must not add another (a ", ," sequence
            // would make the generated array invalid C).
            if (row == 0 && col == 0) file << "\n  ";
            else if (col == 0) file << "  ";
            else file << ", ";
            file << "0x" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byteVal);
        }
        if (row != height - 1) file << ",\n  ";
    }
    file << "\n};\n";
    return true;
}
// XpmReader
// Implementation of XpmRead function to load XPM3 images.
// Supports transparent colour ("None") and hexadecimal colour specifications.
// Outputs RGB (channels=3) or RGBA (channels=4) data.
/**
 * Parse a hexadecimal colour string into RGB triple.
 * Supports "#RGB" and "#RRGGBB" formats.
 * Returns true on success, false otherwise.
 */
static bool parseHexColor(const std::string& str, uint8_t& r, uint8_t& g, uint8_t& b) {
    if (str.empty() || str[0] != '#') return false;
    size_t len = str.length();
    if (len == 4) { // #RGB
        r = static_cast<uint8_t>((std::stoi(str.substr(1,1), nullptr, 16) * 17) & 0xFF);
        g = static_cast<uint8_t>((std::stoi(str.substr(2,1), nullptr, 16) * 17) & 0xFF);
        b = static_cast<uint8_t>((std::stoi(str.substr(3,1), nullptr, 16) * 17) & 0xFF);
        return true;
    } else if (len == 7) { // #RRGGBB
        r = static_cast<uint8_t>(std::stoi(str.substr(1,2), nullptr, 16));
        g = static_cast<uint8_t>(std::stoi(str.substr(3,2), nullptr, 16));
        b = static_cast<uint8_t>(std::stoi(str.substr(5,2), nullptr, 16));
        return true;
    }
    return false;
}
/**
 * Read an XPM3 image file.
 * @param filename  Path to the XPM file.
 * @param width     Output image width.
 * @param height    Output image height.
 * @param channels  Output number of channels (3 = RGB, 4 = RGBA).
 * @param pixels    Output pixel data (caller must delete[] it).
 * @return          true on success, false on failure.
 */
static bool XpmRead(const std::string& filename,
                    int& width,
                    int& height,
                    int& channels,
                    unsigned char*& pixels) {
    // Open file in binary mode (though it's text)
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open())
        return false;

    // Collect all lines that are string literals (start with a double quote)
    // Also skip the "static char*..." and "};" lines.
    std::vector<std::string> literalLines;
    std::string line;
    while (std::getline(file, line)) {
        // Trim leading whitespace
        size_t pos = line.find_first_not_of(" \t");
        if (pos == std::string::npos) continue;
        if (line[pos] == '"') {
            // Extract content between the first pair of double quotes
            size_t end = line.find('"', pos + 1);
            if (end != std::string::npos) {
                literalLines.push_back(line.substr(pos + 1, end - pos - 1));
            }
        }
    }
    file.close();

    if (literalLines.empty())
        return false;

    // ---------- Parse <Values> string ----------
    // Format: width height num_colors chars_per_pixel [hotspot_x hotspot_y] [XPMEXT]
    std::istringstream iss(literalLines[0]);
    int numColors = 0, charsPerPixel = 0;
    if (!(iss >> width >> height >> numColors >> charsPerPixel))
        return false;
    if (width <= 0 || height <= 0 || numColors <= 0 || charsPerPixel <= 0)
        return false;

    // Ensure we have enough lines
    if (literalLines.size() < 1 + numColors + height)
        return false;

    // ---------- Parse <Colors> section ----------
    // Format: "chars c colour_definition"
    // We build a mapping from the character string (length charsPerPixel) to RGBA.
    // Also detect if any transparent colour is present.
    std::unordered_map<std::string, uint32_t> colourMap;
    bool hasTransparency = false;

    for (int i = 0; i < numColors; ++i) {
        const std::string& colLine = literalLines[1 + i];
        if (colLine.length() < (size_t)charsPerPixel + 3) // at least "X c Y"
            continue;

        // Extract the key (chars)
        std::string key = colLine.substr(0, charsPerPixel);
        // Find the "c " token (color keyword)
        size_t cPos = colLine.find(" c ", charsPerPixel);
        if (cPos == std::string::npos)
            continue;

        // Extract colour definition (skip leading spaces)
        size_t defStart = cPos + 3;
        while (defStart < colLine.size() && std::isspace(static_cast<unsigned char>(colLine[defStart])))
            ++defStart;
        std::string colourDef;
        // Colour definition ends at end of line or at space (if more tokens exist)
        size_t defEnd = defStart;
        while (defEnd < colLine.size() && !std::isspace(static_cast<unsigned char>(colLine[defEnd])))
            ++defEnd;
        colourDef = colLine.substr(defStart, defEnd - defStart);

        uint8_t r = 0, g = 0, b = 0, a = 255;
        if (colourDef == "None") {
            hasTransparency = true;
            a = 0; // fully transparent
        } else if (colourDef.size() > 0 && colourDef[0] == '#') {
            if (!parseHexColor(colourDef, r, g, b)) {
                // Invalid hex colour -> fallback to black
                r = g = b = 0;
            }
        } else {
            // Named colour -- not fully supported; default to black.
            // For better compatibility, you could add a small lookup table here.
            r = g = b = 0;
        }

        // Pack as RGBA (0xRRGGBBAA) for fast unpacking later
        uint32_t packed = (static_cast<uint32_t>(r) << 24) |
                          (static_cast<uint32_t>(g) << 16) |
                          (static_cast<uint32_t>(b) << 8)  |
                          static_cast<uint32_t>(a);
        colourMap[key] = packed;
    }

    // Determine output channels based on transparency
    channels = hasTransparency ? 4 : 3;

    // Allocate pixel buffer
    size_t totalPixels = static_cast<size_t>(width) * height;
    bool localBufOwner = (pixels == nullptr);
    if (localBufOwner) {
        pixels = (unsigned char*)malloc(totalPixels * channels);
        if (!pixels) return false;
    }

    // ---------- Parse <Pixels> section ----------
    // Each line contains exactly width * charsPerPixel characters.
    for (int row = 0; row < height; ++row) {
        const std::string& pixLine = literalLines[1 + numColors + row];
        if (pixLine.length() < static_cast<size_t>(width * charsPerPixel))
            continue;

        unsigned char* outRow = pixels + row * width * channels;
        for (int col = 0; col < width; ++col) {
            std::string key = pixLine.substr(col * charsPerPixel, charsPerPixel);
            auto it = colourMap.find(key);
            uint32_t rgba = (it != colourMap.end()) ? it->second : 0x000000FF; // fallback opaque black

            uint8_t r = static_cast<uint8_t>(rgba >> 24);
            uint8_t g = static_cast<uint8_t>(rgba >> 16);
            uint8_t b = static_cast<uint8_t>(rgba >> 8);
            uint8_t a = static_cast<uint8_t>(rgba);

            if (channels == 3) {
                // RGB: ignore alpha, use black for transparent (or you could use a background colour)
                outRow[col * 3 + 0] = (a == 0) ? 0 : r;
                outRow[col * 3 + 1] = (a == 0) ? 0 : g;
                outRow[col * 3 + 2] = (a == 0) ? 0 : b;
            } else { // channels == 4
                outRow[col * 4 + 0] = r;
                outRow[col * 4 + 1] = g;
                outRow[col * 4 + 2] = b;
                outRow[col * 4 + 3] = a;
            }
        }
    }

    // Transfer ownership on success -- the caller gets a raw pointer while
    // xpmBuf guarantees lifetime until the next XpmRead or exit.
    static std::shared_ptr<unsigned char> xpmBuf = nullptr;
    if (localBufOwner)
        xpmBuf = std::shared_ptr<unsigned char>(pixels, free);
    return true;
}
static bool XpmWrite(const std::string& filename,
    int width,
    int height,
    int channels,
    unsigned char* pixels) {

    std::ofstream file(filename);
    if (!file.is_open()) return false;
    int dataSize = width * height * channels;
    std::map<uint32_t, char> colorIndex;
    char nextChar = 'a';
    for (size_t i = 0; i < dataSize; i += 3) {
        uint32_t rgb = (pixels[i] << 16) | (pixels[i + 1] << 8) | pixels[i + 2];
        if (colorIndex.find(rgb) == colorIndex.end() && nextChar <= 'z')
            colorIndex[rgb] = nextChar++;
    }
    int ncolors = static_cast<int>(colorIndex.size());
    int charspp = 1;

    file << "/* XPM */\n";
    file << "static char *xpm_data[] = {\n";
    file << "\"" << width << " " << height << " " << ncolors << " " << charspp << "\",\n";

    for (const auto& entry : colorIndex) {
        file << "\"" << entry.second << " c #" << std::hex << std::setw(6) << std::setfill('0') << entry.first << "\",\n";
    }

    for (int r = 0; r < height; ++r) {
        file << "\"";
        for (int c = 0; c < width; ++c) {
            int idx = (r * width + c) * 3;
            uint32_t rgb = (pixels[idx] << 16) | (pixels[idx + 1] << 8) | pixels[idx + 2];
            file << colorIndex[rgb];
        }
        file << "\"";
        if (r != height - 1) file << ",";
        file << "\n";
    }
    file << "};\n";
    return true;
}
#endif