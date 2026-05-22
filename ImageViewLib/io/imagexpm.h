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

static bool parseDefine(const std::string& line, const std::string& suffix, int& value) {
    std::regex reg("#define\\s+\\w+_" + suffix + "\\s+(\\d+)");
    std::smatch match;
    if (std::regex_search(line, match, reg)) {
        value = std::stoi(match[1]);
        return true;
    }
    return false;
}

static bool extractBitsArray(std::ifstream& file, std::vector<uint8_t>& bytes) {
    file.clear();
    file.seekg(0, std::ios::beg);
    std::string line;
    bool inArray = false;
    std::string arrayContent;
    int braceLevel = 0;

    while (std::getline(file, line)) {
        if (!inArray) {
            if (line.find("static unsigned char") != std::string::npos ||
                line.find("static const unsigned char") != std::string::npos) {
                size_t bracePos = line.find('{');
                if (bracePos != std::string::npos) {
                    inArray = true;
                    braceLevel = 1;
                    arrayContent = line.substr(bracePos + 1);
                }
            }
        }
        else {
            arrayContent += line;
            for (char ch : line) {
                if (ch == '{') braceLevel++;
                else if (ch == '}') braceLevel--;
            }
            if (braceLevel == 0) {
                size_t endPos = arrayContent.find('}');
                if (endPos != std::string::npos)
                    arrayContent = arrayContent.substr(0, endPos);
                break;
            }
        }
    }

    if (arrayContent.empty()) return false;

    std::regex hexRegex("0x[0-9A-Fa-f]+");
    std::sregex_iterator it(arrayContent.begin(), arrayContent.end(), hexRegex);
    std::sregex_iterator end;
    for (; it != end; ++it)
        bytes.push_back(static_cast<uint8_t>(std::stoul(it->str(), nullptr, 16)));
    return !bytes.empty();
}

static bool XbmRead(const std::string& filename,
    int& width,
    int& height,
    int& channels,
    unsigned char*& pixels
) {
    std::ifstream file(filename);
    if (!file.is_open()) return false;

    bool gotWidth = false, gotHeight = false;
    std::string line;
    while (std::getline(file, line)) {
        if (!gotWidth && parseDefine(line, "width", width)) gotWidth = true;
        if (!gotHeight && parseDefine(line, "height", height)) gotHeight = true;
        if (gotWidth && gotHeight) break;
    }
    if (!gotWidth || !gotHeight) return false;

    std::vector<uint8_t> bytes;
    if (!extractBitsArray(file, bytes)) return false;
    int totalBits = width * height;
    int expectedBytes = (totalBits + 7) / 8;
    if (bytes.size() < static_cast<size_t>(expectedBytes)) return false;

    for (int i = 0; i < totalBits; ++i) {
        int byteIdx = i / 8;
        int bitIdx = 7 - (i % 8);
        pixels[i] = (bytes[byteIdx] >> bitIdx) & 1;
    }
    channels = 1;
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
                    byteVal |= (1 << (7 - bit));
            }
            if (row == 0 && col == 0) file << "\n  ";
            else file << ", ";
            file << "0x" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byteVal);
        }
        if (row != height - 1) file << ",\n  ";
    }
    file << "\n};\n";
    return true;
}

static bool XpmRead(const std::string& filename,
    int& width,
    int& height,
    int& channels,
    unsigned char*& pixels
) {
    std::ifstream file(filename);
    if (!file.is_open()) return false;
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line.find("/* XPM */") != std::string::npos) continue;
        std::smatch match;
        if (std::regex_search(line, match, std::regex("\"\\s*(\\d+)\\s+(\\d+)\\s+(\\d+)\\s+(\\d+)"))) {
            width = std::stoi(match[1]);
            height = std::stoi(match[2]);
            int ncolors = std::stoi(match[3]);
            int charspp = std::stoi(match[4]);

            std::unordered_map<std::string, uint32_t> colorMap;
            for (int i = 0; i < ncolors; ++i) {
                if (!std::getline(file, line)) return false;
                std::regex color_regex("\"([^\\s]+)\\s+c\\s+(\\S+)\"");
                if (std::regex_search(line, match, color_regex)) {
                    std::string ch = match[1];
                    std::string colorSpec = match[2];
                    uint32_t rgb = 0;
                    if (colorSpec == "None") rgb = 0;
                    else if (colorSpec.size() == 7 && colorSpec[0] == '#')
                        rgb = std::stoul(colorSpec.substr(1), nullptr, 16);
                    colorMap[ch] = rgb;
                }
            }
            for (int r = 0; r < height; ++r) {
                if (!std::getline(file, line)) return false;
                std::regex pixel_line("\"([^\"]+)\"");
                if (std::regex_search(line, match, pixel_line)) {
                    std::string rowStr = match[1];
                    for (int c = 0; c < width; ++c) {
                        std::string ch = rowStr.substr(c * charspp, charspp);
                        auto it = colorMap.find(ch);
                        if (it != colorMap.end()) {
                            uint32_t rgb = it->second;
                            int idx = (r * width + c) * 3;
                            pixels[idx] = (rgb >> 16) & 0xFF;
                            pixels[idx + 1] = (rgb >> 8) & 0xFF;
                            pixels[idx + 2] = rgb & 0xFF;
                        }
                    }
                }
            }
            channels = 3;
            return true;
        }
    }
    return false;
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