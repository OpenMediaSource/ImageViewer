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

    std::string SourceExtensionWithDot(const std::string& inputPath)
    {
        const std::string fileName = ImageUtils::GetFileName(inputPath);
        const size_t dot = fileName.find_last_of('.');
        if (dot == std::string::npos || dot == 0)
            return std::string();
        return fileName.substr(dot);
    }

    std::string ExpandRenameTemplate(const std::string& nameTemplate,
        const std::string& stem, int index, int numberWidth)
    {
        std::string number = std::to_string(index);
        if (numberWidth > 0)
        {
            while (number.size() < static_cast<size_t>(numberWidth))
                number.insert(number.begin(), '0');
        }

        std::string result;
        result.reserve(nameTemplate.size() + stem.size() + number.size());
        for (size_t i = 0; i < nameTemplate.size();)
        {
            if (nameTemplate.compare(i, 6, "{name}") == 0)
            {
                result += stem;
                i += 6;
            }
            else if (nameTemplate.compare(i, 7, "{index}") == 0)
            {
                result += number;
                i += 7;
            }
            else
            {
                result += nameTemplate[i];
                ++i;
            }
        }
        return result;
    }

    std::string AppendRenameNumber(const std::string& fileName, int suffix)
    {
        const std::string suffixText = "_" + std::to_string(suffix);
        const size_t dot = fileName.find_last_of('.');
        if (dot == std::string::npos || dot == 0)
            return fileName + suffixText;
        return fileName.substr(0, dot) + suffixText + fileName.substr(dot);
    }

    RenameNameError ValidateRenameFileName(const std::string& fileName)
    {
        if (fileName.empty())
            return RENAME_NAME_EMPTY;
        if (fileName.size() > 255)
            return RENAME_NAME_TOO_LONG;

        static const std::string kIllegalChars = "<>:\"/\\|?*";
        for (unsigned char c : fileName)
        {
            if (c < 0x20 || kIllegalChars.find(static_cast<char>(c))
                != std::string::npos)
                return RENAME_NAME_INVALID_CHAR;
        }

        const char last = fileName.back();
        if (last == '.' || last == ' ')
            return RENAME_NAME_TRAILING_DOT_OR_SPACE;

        const size_t firstDot = fileName.find('.');
        std::string base = (firstDot == std::string::npos)
            ? fileName : fileName.substr(0, firstDot);
        while (!base.empty()
            && (base.back() == ' ' || base.back() == '.'))
            base.pop_back();
        if (base.empty())
            return RENAME_NAME_OK;

        std::transform(base.begin(), base.end(), base.begin(),
            [](unsigned char c) {
                return static_cast<char>(std::toupper(c));
            });
        static const char* kReserved[] = {
            "CON", "PRN", "AUX", "NUL",
            "COM1", "COM2", "COM3", "COM4", "COM5",
            "COM6", "COM7", "COM8", "COM9",
            "LPT1", "LPT2", "LPT3", "LPT4", "LPT5",
            "LPT6", "LPT7", "LPT8", "LPT9"
        };
        for (const char* reserved : kReserved)
        {
            if (base == reserved)
                return RENAME_NAME_RESERVED;
        }
        return RENAME_NAME_OK;
    }

    std::string NormalizePathForCompare(const std::string& path)
    {
        std::string normalized = path;
        for (;;)
        {
            if (normalized.size() >= 2 && normalized[0] == '.'
                && normalized[1] == '/')
                normalized.erase(0, 2);
#ifdef _WIN32
            else if (normalized.size() >= 2 && normalized[0] == '.'
                && normalized[1] == '\\')
                normalized.erase(0, 2);
#endif
            else
                break;
        }
#ifdef _WIN32
        for (char& c : normalized)
        {
            if (c == '/')
                c = '\\';
            c = static_cast<char>(
                std::tolower(static_cast<unsigned char>(c)));
        }
#endif
        return normalized;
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
