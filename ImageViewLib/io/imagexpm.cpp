#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "imagexpm.h"

namespace {

bool ParseHexColor(const std::string& str, uint8_t& r, uint8_t& g, uint8_t& b)
{
    if (str.empty() || str[0] != '#')
        return false;
    const size_t len = str.length();
    if (len == 4) {
        r = static_cast<uint8_t>((std::stoi(str.substr(1, 1), nullptr, 16) * 17) & 0xFF);
        g = static_cast<uint8_t>((std::stoi(str.substr(2, 1), nullptr, 16) * 17) & 0xFF);
        b = static_cast<uint8_t>((std::stoi(str.substr(3, 1), nullptr, 16) * 17) & 0xFF);
        return true;
    }
    if (len == 7) {
        r = static_cast<uint8_t>(std::stoi(str.substr(1, 2), nullptr, 16));
        g = static_cast<uint8_t>(std::stoi(str.substr(3, 2), nullptr, 16));
        b = static_cast<uint8_t>(std::stoi(str.substr(5, 2), nullptr, 16));
        return true;
    }
    return false;
}

} // namespace

bool XbmRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
    if (!filename)
        return false;

    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open())
        return false;

    std::string content((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    file.close();

    int width = 0;
    int height = 0;
    const char* data = content.c_str();
    const size_t len = content.length();

    auto parseMacro = [&](const char* macroName) -> int {
        const std::string pattern = "#define";
        size_t pos = 0;
        while ((pos = content.find(pattern, pos)) != std::string::npos) {
            size_t nameStart = pos + pattern.length();
            while (nameStart < len &&
                   std::isspace(static_cast<unsigned char>(content[nameStart])))
                ++nameStart;
            if (nameStart >= len)
                break;

            size_t nameEnd = nameStart;
            while (nameEnd < len &&
                   (std::isalnum(static_cast<unsigned char>(content[nameEnd])) ||
                    content[nameEnd] == '_'))
                ++nameEnd;

            std::string macro = content.substr(nameStart, nameEnd - nameStart);
            if (macro.length() >= strlen(macroName) &&
                macro.substr(macro.length() - strlen(macroName)) == macroName) {
                size_t valStart = nameEnd;
                while (valStart < len &&
                       std::isspace(static_cast<unsigned char>(content[valStart])))
                    ++valStart;
                if (valStart >= len)
                    break;

                char* end = nullptr;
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
    if (width <= 0 || height <= 0 || width > MAX_DIMENSION || height > MAX_DIMENSION)
        return false;

    size_t braceStart = 0;
    {
        bool inBlock = false, inLine = false;
        while (braceStart < len) {
            char c = data[braceStart];
            if (inBlock) {
                if (c == '*' && braceStart + 1 < len && data[braceStart + 1] == '/') {
                    inBlock = false;
                    ++braceStart;
                }
            } else if (inLine) {
                if (c == '\n')
                    inLine = false;
            } else if (c == '/' && braceStart + 1 < len && data[braceStart + 1] == '*') {
                inBlock = true;
                ++braceStart;
            } else if (c == '/' && braceStart + 1 < len && data[braceStart + 1] == '/') {
                inLine = true;
                ++braceStart;
            } else if (c == '{') {
                break;
            }
            ++braceStart;
        }
    }
    if (braceStart >= len)
        return false;

    const size_t braceEnd = content.find('}', braceStart);
    if (braceEnd == std::string::npos)
        return false;

    std::string arrayData = content.substr(braceStart + 1, braceEnd - braceStart - 1);

    std::vector<uint8_t> bytes;
    bytes.reserve(static_cast<size_t>((width + 7) / 8) * height);

    size_t pos = 0;
    while (pos < arrayData.length()) {
        while (pos < arrayData.length() &&
               !std::isxdigit(static_cast<unsigned char>(arrayData[pos])))
            ++pos;
        if (pos >= arrayData.length())
            break;

        char* end = nullptr;
        unsigned long val = strtoul(arrayData.c_str() + pos, &end, 16);
        if (end == arrayData.c_str() + pos)
            break;
        bytes.push_back(static_cast<uint8_t>(val));
        pos = end - arrayData.c_str();
    }

    const int bytesPerRow = (width + 7) / 8;
    const int expectedBytes = bytesPerRow * height;
    if (bytes.size() < static_cast<size_t>(expectedBytes))
        return false;

    Image::ImageBuffer pixels = Image::ImageBuffer::Alloc(width, height, 1);
    if (!pixels.Valid())
        return false;

    for (int y = 0; y < height; ++y) {
        const uint8_t* row = bytes.data() + static_cast<size_t>(y) * bytesPerRow;
        unsigned char* outRow = pixels.Row(y);
        for (int x = 0; x < width; ++x) {
            const int bit = (row[x / 8] >> (x % 8)) & 1;
            outRow[x] = bit ? 255 : 0;
        }
    }

    out = std::move(pixels);
    return true;
}

bool XbmWrite(const std::string& filename, int width, int height,
              unsigned char* pixels)
{
    std::ofstream file(filename);
    if (!file.is_open())
        return false;

    const size_t dotPos = filename.rfind('.');
    std::string varName = (dotPos == std::string::npos) ? filename : filename.substr(0, dotPos);
    std::regex invalidChars("[^a-zA-Z0-9_]");
    varName = std::regex_replace(varName, invalidChars, "_");

    file << "#define " << varName << "_width " << width << "\n";
    file << "#define " << varName << "_height " << height << "\n";
    file << "static unsigned char " << varName << "_bits[] = {";

    const int bytesPerRow = (width + 7) / 8;
    for (int row = 0; row < height; ++row) {
        for (int col = 0; col < bytesPerRow; ++col) {
            uint8_t byteVal = 0;
            const int startBit = col * 8;
            for (int bit = 0; bit < 8; ++bit) {
                const int pixelIdx = row * width + startBit + bit;
                if (pixelIdx < width * height && pixels[pixelIdx])
                    byteVal |= (1 << bit);
            }
            if (row == 0 && col == 0)
                file << "\n  ";
            else if (col == 0)
                file << "  ";
            else
                file << ", ";
            file << "0x" << std::hex << std::setw(2) << std::setfill('0')
                 << static_cast<int>(byteVal);
        }
        if (row != height - 1)
            file << ",\n  ";
    }
    file << "\n};\n";
    return true;
}

bool XpmRead(const char* filename, Image::ImageBuffer& out)
{
    out.Reset();
    if (!filename)
        return false;

    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open())
        return false;

    std::vector<std::string> literalLines;
    std::string line;
    while (std::getline(file, line)) {
        size_t pos = line.find_first_not_of(" \t");
        if (pos == std::string::npos)
            continue;
        if (line[pos] == '"') {
            const size_t end = line.find('"', pos + 1);
            if (end != std::string::npos)
                literalLines.push_back(line.substr(pos + 1, end - pos - 1));
        }
    }
    file.close();

    if (literalLines.empty())
        return false;

    std::istringstream iss(literalLines[0]);
    int width = 0, height = 0, numColors = 0, charsPerPixel = 0;
    if (!(iss >> width >> height >> numColors >> charsPerPixel))
        return false;
    if (width <= 0 || height <= 0 || numColors <= 0 || charsPerPixel <= 0)
        return false;
    if (literalLines.size() < static_cast<size_t>(1 + numColors + height))
        return false;

    std::unordered_map<std::string, uint32_t> colourMap;
    bool hasTransparency = false;

    for (int i = 0; i < numColors; ++i) {
        const std::string& colLine = literalLines[1 + i];
        if (colLine.length() < static_cast<size_t>(charsPerPixel) + 3)
            continue;

        const std::string key = colLine.substr(0, charsPerPixel);
        const size_t cPos = colLine.find(" c ", charsPerPixel);
        if (cPos == std::string::npos)
            continue;

        size_t defStart = cPos + 3;
        while (defStart < colLine.size() &&
               std::isspace(static_cast<unsigned char>(colLine[defStart])))
            ++defStart;

        size_t defEnd = defStart;
        while (defEnd < colLine.size() &&
               !std::isspace(static_cast<unsigned char>(colLine[defEnd])))
            ++defEnd;
        const std::string colourDef = colLine.substr(defStart, defEnd - defStart);

        uint8_t r = 0, g = 0, b = 0, a = 255;
        if (colourDef == "None") {
            hasTransparency = true;
            a = 0;
        } else if (!colourDef.empty() && colourDef[0] == '#') {
            if (!ParseHexColor(colourDef, r, g, b))
                r = g = b = 0;
        } else {
            r = g = b = 0;
        }

        const uint32_t packed = (static_cast<uint32_t>(r) << 24) |
                                (static_cast<uint32_t>(g) << 16) |
                                (static_cast<uint32_t>(b) << 8) |
                                static_cast<uint32_t>(a);
        colourMap[key] = packed;
    }

    const int channels = hasTransparency ? 4 : 3;
    Image::ImageBuffer pixels = Image::ImageBuffer::Alloc(width, height, channels);
    if (!pixels.Valid())
        return false;

    for (int row = 0; row < height; ++row) {
        const std::string& pixLine = literalLines[1 + numColors + row];
        unsigned char* outRow = pixels.Row(row);
        if (pixLine.length() < static_cast<size_t>(width) * charsPerPixel)
            continue;

        for (int col = 0; col < width; ++col) {
            const std::string key = pixLine.substr(static_cast<size_t>(col) * charsPerPixel,
                                                   charsPerPixel);
            auto it = colourMap.find(key);
            const uint32_t rgba = (it != colourMap.end()) ? it->second : 0x000000FF;

            const uint8_t r = static_cast<uint8_t>(rgba >> 24);
            const uint8_t g = static_cast<uint8_t>(rgba >> 16);
            const uint8_t b = static_cast<uint8_t>(rgba >> 8);
            const uint8_t a = static_cast<uint8_t>(rgba);

            if (channels == 3) {
                outRow[col * 3 + 0] = (a == 0) ? 0 : r;
                outRow[col * 3 + 1] = (a == 0) ? 0 : g;
                outRow[col * 3 + 2] = (a == 0) ? 0 : b;
            } else {
                outRow[col * 4 + 0] = r;
                outRow[col * 4 + 1] = g;
                outRow[col * 4 + 2] = b;
                outRow[col * 4 + 3] = a;
            }
        }
    }

    out = std::move(pixels);
    return true;
}

bool XpmWrite(const std::string& filename, int width, int height,
              int channels, unsigned char* pixels)
{
    std::ofstream file(filename);
    if (!file.is_open())
        return false;

    const int dataSize = width * height * channels;
    std::map<uint32_t, char> colorIndex;
    char nextChar = 'a';
    for (int i = 0; i < dataSize; i += 3) {
        const uint32_t rgb = (pixels[i] << 16) | (pixels[i + 1] << 8) | pixels[i + 2];
        if (colorIndex.find(rgb) == colorIndex.end() && nextChar <= 'z')
            colorIndex[rgb] = nextChar++;
    }
    const int ncolors = static_cast<int>(colorIndex.size());
    const int charspp = 1;

    file << "/* XPM */\n";
    file << "static char *xpm_data[] = {\n";
    file << "\"" << width << " " << height << " " << ncolors << " " << charspp << "\",\n";

    for (const auto& entry : colorIndex) {
        file << "\"" << entry.second << " c #" << std::hex << std::setw(6)
             << std::setfill('0') << entry.first << "\",\n";
    }

    for (int r = 0; r < height; ++r) {
        file << "\"";
        for (int c = 0; c < width; ++c) {
            const int idx = (r * width + c) * 3;
            const uint32_t rgb = (pixels[idx] << 16) | (pixels[idx + 1] << 8) | pixels[idx + 2];
            file << colorIndex[rgb];
        }
        file << "\"";
        if (r != height - 1)
            file << ",";
        file << "\n";
    }
    file << "};\n";
    return true;
}
