// Shared path helpers for the job workers.

#include "job_utils.h"

#include <algorithm>
#include <cctype>
#include <vector>

#include "imageformat.h"
#include "imageutils.h"

namespace Application
{
    namespace
    {
        std::string NormalizeExtension(std::string extension)
        {
            if (!extension.empty() && extension.front() == '.')
                extension.erase(extension.begin());
            std::transform(extension.begin(), extension.end(),
                extension.begin(), [](unsigned char c) {
                    return static_cast<char>(std::tolower(c));
                });
            return extension;
        }

        std::string SourceDirectory(const std::string& inputPath)
        {
            const size_t slash = inputPath.find_last_of("/\\");
            return (slash == std::string::npos)
                ? std::string() : inputPath.substr(0, slash);
        }
    }

    std::string JoinDir(const std::string& directory,
        const std::string& name)
    {
#ifdef _WIN32
        const char separator = '\\';
#else
        const char separator = '/';
#endif
        if (directory.empty())
            return name;
        const char last = directory.back();
        if (last == '/' || last == '\\')
            return directory + name;
        return directory + separator + name;
    }

    std::string PathStem(const std::string& inputPath)
    {
        std::string fileName = ImageUtils::GetFileName(inputPath);
        const size_t dot = fileName.find_last_of('.');
        std::string stem = (dot == std::string::npos || dot == 0)
            ? fileName : fileName.substr(0, dot);
        if (stem.empty())
            stem = "image";
        return stem;
    }

    std::string SourceExtension(const std::string& inputPath)
    {
        return NormalizeExtension(
            ImageUtils::GetFileExtension(inputPath));
    }

    std::string FormatExtension(int format)
    {
        const std::vector<std::string> extensions =
            Format::GetExtensionsFromFormat(format);
        if (!extensions.empty())
            return NormalizeExtension(extensions.front());
        return NormalizeExtension(Format::MapFormatToString(format));
    }

    std::string OutputExtension(const std::string& inputPath,
        int outputFormat)
    {
        if (outputFormat != 0)
        {
            const std::vector<std::string> extensions =
                Format::GetExtensionsFromFormat(outputFormat);
            if (!extensions.empty())
                return NormalizeExtension(extensions.front());
            return "bin";
        }

        std::string extension = SourceExtension(inputPath);
        return extension.empty() ? "png" : extension;
    }

    std::string BuildOutputPath(const std::string& inputPath,
        const std::string& outputDir, const std::string& suffix,
        const std::string& extension)
    {
        std::string directory = outputDir;
        if (directory.empty())
            directory = SourceDirectory(inputPath);

        std::string normalized = NormalizeExtension(extension);
        if (normalized.empty())
            normalized = "bin";

        return JoinDir(directory,
            PathStem(inputPath) + suffix + "." + normalized);
    }

    std::string BuildImageScaleOutputPath(const std::string& inputPath,
        const std::string& outputDir, int outputFormat,
        const std::string& suffix)
    {
        return BuildOutputPath(inputPath, outputDir, suffix,
            OutputExtension(inputPath, outputFormat));
    }

} // namespace Application
