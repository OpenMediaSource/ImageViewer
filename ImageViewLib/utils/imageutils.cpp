#include <map>
#include <vector>
#include <algorithm>
#include <cctype>
#include <math.h>
#include <assert.h>
#if defined(_WIN32)
#include <malloc.h>
#elif defined(__APPLE__)
#include <malloc/malloc.h>
#else
#include <malloc.h>
#endif
#include <string.h>

#include "log.h"
#include "imageutils.h"
#include "md5.h"
#include <fstream>
#include <iostream>
#ifdef _WIN32
#define F_OK 0
#else
#include <sys/time.h>
#endif
namespace ImageUtils
{
    std::string GetFileExtension(const std::string& filename) {
        size_t lastSlash = filename.find_last_of("/\\");
        size_t lastDot = filename.find_last_of('.');
        if (lastDot == std::string::npos) {
            return "";
        }
        if (lastSlash != std::string::npos && lastDot < lastSlash) {
            return "";
        }
        size_t nameStart = (lastSlash == std::string::npos) ? 0 : lastSlash + 1;
        if (lastDot == nameStart) {
            return "";
        }
        std::string ext = filename.substr(lastDot + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        return ext;
    }
    unsigned long GetCurrentTime()
    {
#ifdef _WIN32
        FILETIME file_time;
        GetSystemTimeAsFileTime(&file_time);
        ULARGE_INTEGER ularge;
        ularge.LowPart = file_time.dwLowDateTime;
        ularge.HighPart = file_time.dwHighDateTime;
        return (ularge.QuadPart - 116444736000000000ULL) / 10000;
#else
        struct timeval tv;
        gettimeofday(&tv, NULL);
        return tv.tv_sec * 1000000 + tv.tv_usec;
#endif
    }


    /**
     * Get file size using C++ streams.
     *
     * @param filePath Path to the file.
     * @return File size in bytes, or -1 on error.
     */
    long long GetFileSize(const std::string& filePath) {
        std::ifstream file(filePath, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            return -1;
        }
        std::streamsize size = file.tellg();
        file.close();
        return static_cast<long long>(size);
    }
    std::string GetFileName(const std::string& path)
    {
        size_t pos = path.find_last_of("/\\");
        if (pos != std::string::npos)
            return path.substr(pos + 1);
        return path;
    }

    std::string GetFileMD5(const std::string& path)
    {
        unsigned char digest[ImageUtils::MD5::DIGEST_LEN];
        if (!ImageUtils::MD5::DigestFile(path, digest))
            return "";
        return ImageUtils::MD5::ToHex(digest);
    }

    std::string GetImageMD5(const void* data, size_t len)
    {
        if (data == nullptr && len > 0)
            return "";
        unsigned char digest[ImageUtils::MD5::DIGEST_LEN];
        ImageUtils::MD5::Digest(data, len, digest);
        return ImageUtils::MD5::ToHex(digest);
    }

}