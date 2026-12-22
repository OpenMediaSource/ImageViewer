#include "app_common.h"
#include "app_fs.h"

namespace Application
{
    // ========================================================================
    // Cross-platform filesystem utility functions
    // (replaces std::filesystem for MinGW GCC 8.x compatibility)
    // ========================================================================

    bool FileExists(const std::string& path)
    {
#ifdef _WIN32
        DWORD attrs = GetFileAttributesA(path.c_str());
        return (attrs != INVALID_FILE_ATTRIBUTES);
#else
        struct stat st;
        return (stat(path.c_str(), &st) == 0);
#endif
    }

    bool IsDirectoryPath(const std::string& path)
    {
#ifdef _WIN32
        DWORD attrs = GetFileAttributesA(path.c_str());
        return (attrs != INVALID_FILE_ATTRIBUTES &&
            (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0);
#else
        struct stat st;
        return (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode));
#endif
    }

    std::string GetDirectoryFromFilePath(const std::string& filePath)
    {
        const size_t pos = filePath.find_last_of("/\\");
        if (pos == std::string::npos)
            return ".";
        if (pos == 0)
            return filePath.substr(0, 1);
#ifdef _WIN32
        if (pos == 2 && filePath.size() > 1 && filePath[1] == ':')
            return filePath.substr(0, 3);
#endif
        return filePath.substr(0, pos);
    }
    // ========================================================================
    // Image file extension check
    // ========================================================================
    bool IsImageFile(const std::string& path)
    {
        // Derived from the library's decodable *file* formats, so the open /
        // drag-drop filter stays in sync with actual codec support (and drops
        // extensions no decoder handles, e.g. .svg / .jp2). Raw pixel formats
        // (RGB/YUV/BAYER) are intentionally excluded.
        static const std::vector<std::string> extensions = [] {
            std::vector<std::string> exts;
            for (int f : Format::QueryReadableFormats()) {
                if (!Format::IsNormalFormat(f)) continue;
                for (const std::string& s : Format::GetExtensionsFromFormat(f))
                    exts.push_back("." + s);
            }
            return exts;
        }();
        std::string lower = path;
        std::transform(lower.begin(), lower.end(), lower.begin(),
            [](unsigned char c) { return (char)std::tolower(c); });
        for (const auto& ext : extensions)
        {
            if (lower.size() >= ext.size() &&
                lower.compare(lower.size() - ext.size(), ext.size(), ext) == 0)
                return true;
        }
        return false;
    }

    // ========================================================================
    // Scan directory for image files (non-recursive, current directory only)
    // ========================================================================
    std::vector<std::string> ScanDirectoryForImages(const std::string& dirPath)
    {
        std::vector<std::string> imageFiles;
#ifdef _WIN32
        std::string searchPath = dirPath + "\\*";
        WIN32_FIND_DATAA findData;
        HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);
        if (hFind != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                {
                    std::string fullPath = dirPath + "\\" + findData.cFileName;
                    if (IsImageFile(fullPath))
                        imageFiles.push_back(fullPath);
                }
            } while (FindNextFileA(hFind, &findData));
            FindClose(hFind);
        }
#else
        DIR* dir = opendir(dirPath.c_str());
        if (dir)
        {
            struct dirent* entry;
            while ((entry = readdir(dir)) != nullptr)
            {
                std::string fullPath = dirPath + "/" + entry->d_name;
                struct stat st;
                if (stat(fullPath.c_str(), &st) == 0 && S_ISREG(st.st_mode))
                {
                    if (IsImageFile(fullPath))
                        imageFiles.push_back(fullPath);
                }
            }
            closedir(dir);
        }
#endif
        return imageFiles;
    }

    std::string NormalizeExtension(const std::string& extension)
    {
        std::string normalized = extension;
        if (!normalized.empty() && normalized.front() == '.')
            normalized.erase(normalized.begin());
        std::transform(normalized.begin(), normalized.end(), normalized.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return normalized;
    }

    // ========================================================================
    // Scan directory for files matching a set of extensions. Unlike
    // ScanDirectoryForImages this does not filter through IsImageFile, so it
    // can also list raw pixel formats (YUV/RGB) used by the batch modes.
    // ========================================================================
    std::vector<std::string> ScanDirectoryByExtensions(
        const std::string& dirPath, const std::vector<std::string>& extensions)
    {
        std::vector<std::string> matchedFiles;
        std::vector<std::string> filters;
        filters.reserve(extensions.size());
        for (const auto& extension : extensions)
        {
            const std::string normalized = NormalizeExtension(extension);
            if (!normalized.empty())
                filters.push_back(normalized);
        }

        auto matchesFilters = [&filters](const std::string& filePath) {
            if (filters.empty())
                return true;
            const std::string extension = ImageUtils::GetFileExtension(filePath);
            return std::find(filters.begin(), filters.end(), extension)
                != filters.end();
        };
#ifdef _WIN32
        std::string searchPath = dirPath + "\\*";
        WIN32_FIND_DATAA findData;
        HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);
        if (hFind != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                {
                    std::string fullPath = dirPath + "\\" + findData.cFileName;
                    if (matchesFilters(fullPath))
                        matchedFiles.push_back(fullPath);
                }
            } while (FindNextFileA(hFind, &findData));
            FindClose(hFind);
        }
#else
        DIR* dir = opendir(dirPath.c_str());
        if (dir)
        {
            struct dirent* entry;
            while ((entry = readdir(dir)) != nullptr)
            {
                std::string fullPath = dirPath + "/" + entry->d_name;
                struct stat st;
                if (stat(fullPath.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
                    matchesFilters(fullPath))
                {
                    matchedFiles.push_back(fullPath);
                }
            }
            closedir(dir);
        }
#endif
        return matchedFiles;
    }
}
