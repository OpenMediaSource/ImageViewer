#ifndef IMAGEVIEWER_APP_FS_H
#define IMAGEVIEWER_APP_FS_H

#include <string>

namespace Application
{
    bool FileExists(const std::string& path);
    std::string GetDirectoryFromFilePath(const std::string& filePath);
    bool IsImageFile(const std::string& path);
    std::string NormalizeExtension(const std::string& extension);
}

#endif
