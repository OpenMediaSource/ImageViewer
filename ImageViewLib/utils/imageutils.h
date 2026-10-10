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
namespace ImageUtils
{
    /**
     * @brief Get the current system time in milliseconds.
     * @return Millisecond timestamp (platform-dependent epoch).
     */
    unsigned long GetCurrentTime();

    /**
     * @brief Extract the file extension from a path.
     * @param filename  File path or name (e.g. "image.png").
     * @return Lowercase extension without dot (e.g. "png"), or empty if none.
     */
    std::string GetFileExtension(const std::string& filename);

    /**
     * @brief Get the size of a file in bytes.
     * @param filePath  Path to the file.
     * @return File size in bytes, or -1 on error.
     */
    long long GetFileSize(const std::string& filePath);

    /**
     * @brief Extract the file name (with extension) from a full path.
     * @param path  File path (e.g. "/home/user/image.png" or "C:\\dir\\file.txt").
     * @return File name portion after the last separator, or the input itself if no separator found.
     */
    std::string GetFileName(const std::string& path);

    /**
     * @brief Get the MD5 digest of a file as lowercase hex.
     *        Streams the file in chunks (constant memory).
     * @param path  Path to the file.
     * @return 32-character lowercase hex digest, or empty string when the
     *         file cannot be opened or read.
     */
    std::string GetFileMD5(const std::string& path);

    /**
     * @brief Get the MD5 digest of a memory buffer (e.g. decoded pixels)
     *        as lowercase hex.
     * @param data  Buffer bytes (may be nullptr when len == 0).
     * @param len   Buffer length in bytes.
     * @return 32-character lowercase hex digest, or empty string when data
     *         is nullptr and len > 0.
     */
    std::string GetImageMD5(const void* data, size_t len);
};
#endif // IMAGEUTILS_H
