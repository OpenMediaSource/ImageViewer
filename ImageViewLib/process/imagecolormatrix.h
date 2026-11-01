#ifndef IMAGE_COLOR_MATRIX_H
#define IMAGE_COLOR_MATRIX_H

// ============================================================================
// YUV <-> RGB color matrix selection (internal helper, not public API).
//
// The color standard used by every YUV <-> RGB conversion (CPU lookup tables
// and GPU shader uniforms) is resolved ONCE per translation unit at the first
// conversion, from (in priority order):
//
//   1. Environment variable  IMAGE_YUV_COLOR_MATRIX
//      Values: bt601 | bt709 | bt2020 (case-insensitive, 0/1/2 also accepted)
//   2. Config file           imageConfig.txt (working directory)
//      Line:    yuvColorMatrix=bt709
//      (same key=value style as appConfig.txt)
//   3. Default               BT.601 limited range (historical behavior)
//
// Any missing or invalid value falls back to the next level; unknown values
// never produce errors, they just resolve to the default.
//
// The CLI tools implement their --matrix option by setting the environment
// variable for their own process before the first conversion, so this single
// resolver serves every configuration channel with no library-side API.
// ============================================================================

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

/**
 * @brief YUV <-> RGB conversion color matrices (limited range).
 * BT.601: Kr=0.2990 Kb=0.1140 (SD, legacy default)
 * BT.709: Kr=0.2126 Kb=0.0722 (HD)
 * BT.2020: Kr=0.2627 Kb=0.0593 (UHD)
 */
enum YuvColorMatrix {
    YUV_MATRIX_BT601 = 0,
    YUV_MATRIX_BT709,
    YUV_MATRIX_BT2020,
    YUV_MATRIX_MAX
};

#define IMAGE_YUV_MATRIX_ENV "IMAGE_YUV_COLOR_MATRIX"
#define IMAGE_YUV_MATRIX_CONFIG_FILE "imageConfig.txt"
#define IMAGE_YUV_MATRIX_CONFIG_KEY "yuvcolormatrix"

/** @brief Parse "bt601"/"bt709"/"bt2020" (case-insensitive) or "0"/"1"/"2".
 *  @return matrix index, or -1 when the value is not recognized. */
static inline int ParseYuvColorMatrix(const std::string& text)
{
    std::string v;
    for (size_t i = 0; i < text.size(); i++)
        v += static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
    // trim surrounding whitespace
    size_t b = v.find_first_not_of(" \t\r\n");
    size_t e = v.find_last_not_of(" \t\r\n");
    v = (b == std::string::npos) ? "" : v.substr(b, e - b + 1);

    if (v == "bt601" || v == "0") return YUV_MATRIX_BT601;
    if (v == "bt709" || v == "1") return YUV_MATRIX_BT709;
    if (v == "bt2020" || v == "2") return YUV_MATRIX_BT2020;
    return -1;
}

/**
 * @brief Resolve the color matrix for YUV <-> RGB conversions.
 *
 * Called at the entry of every conversion function; the resolution itself
 * runs only once per process (function-local static), so the environment
 * variable and imageConfig.txt are read a single time.
 * @return one of the YuvColorMatrix values (never an error).
 */
static inline int GetYuvColorMatrix(void)
{
    static const int resolved = []() -> int {
        const char* env = std::getenv(IMAGE_YUV_MATRIX_ENV);
        if (env != nullptr)
        {
            int m = ParseYuvColorMatrix(env);
            if (m >= 0)
                return m;
        }
        std::ifstream file(IMAGE_YUV_MATRIX_CONFIG_FILE);
        if (file.is_open())
        {
            std::string line;
            while (std::getline(file, line))
            {
                size_t eq = line.find('=');
                if (eq == std::string::npos)
                    continue;
                std::string key = line.substr(0, eq);
                for (size_t i = 0; i < key.size(); i++)
                    key[i] = static_cast<char>(
                        std::tolower(static_cast<unsigned char>(key[i])));
                if (key == IMAGE_YUV_MATRIX_CONFIG_KEY)
                {
                    int m = ParseYuvColorMatrix(line.substr(eq + 1));
                    if (m >= 0)
                        return m;
                }
            }
        }
        return YUV_MATRIX_BT601;
    }();
    return resolved;
}

#endif
