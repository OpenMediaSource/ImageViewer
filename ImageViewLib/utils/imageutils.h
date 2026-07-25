#ifndef IMAGEUTILS_H
#define IMAGEUTILS_H

#include <iostream>
#include <memory>
#include <vector>
#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#include <unistd.h>
#else
#include <io.h>
#include <windows.h>
#endif

using namespace std;

// ============================================================================
// Cross-platform file I/O and utility functions.
// ============================================================================
namespace NsUtils
{
    /**
     * @brief Get the current system time in milliseconds.
     * @return Millisecond timestamp (platform-dependent epoch).
     */
    unsigned long getCurrentTime();

    /**
     * @brief Extract the file extension from a path.
     * @param filename  File path or name (e.g. "image.png").
     * @return Lowercase extension without dot (e.g. "png"), or empty if none.
     */
    std::string getFileExtension(const std::string& filename);

    /**
     * @brief Get the size of a file in bytes.
     * @param filePath  Path to the file.
     * @return File size in bytes, or -1 on error.
     */
    long long getFileSize(const std::string& filePath);

    /**
     * @brief Extract the file name (with extension) from a full path.
     * @param path  File path (e.g. "/home/user/image.png" or "C:\\dir\\file.txt").
     * @return File name portion after the last separator, or the input itself if no separator found.
     */
    std::string GetFileName(const std::string& path);
};
#endif // IMAGEUTILS_H
