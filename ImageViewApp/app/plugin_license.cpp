#include "plugin_license.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>

namespace Application
{
    namespace
    {
        // Licenses are a few hundred bytes. Anything larger is not a license, so
        // the reader stops early instead of slurping an arbitrary file.
        const size_t kMaxLicenseBytes = 64u * 1024u;
        const size_t kMaxFieldKeyBytes = 32u;
        const size_t kMaxFieldValueBytes = 256u;

        std::string Trim(const std::string& text)
        {
            size_t begin = 0;
            size_t end = text.size();
            // '\r' is trimmed too: a license written with CRLF must parse the
            // same as one written with LF.
            while (begin < end && (text[begin] == ' ' || text[begin] == '\t' ||
                text[begin] == '\r'))
                ++begin;
            while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' ||
                text[end - 1] == '\r'))
                --end;
            return text.substr(begin, end - begin);
        }

        std::string DirectoryOf(const std::string& path)
        {
            const size_t slash = path.find_last_of("\\/");
            if (slash == std::string::npos)
                return std::string();
            return path.substr(0, slash + 1);
        }

        // Payload keys are short identifiers ("product", "licensee", ...). The
        // base64 signature that follows the payload ends in '=' padding, so
        // without this test those lines would parse as bogus fields.
        bool IsFieldKey(const std::string& key)
        {
            if (key.empty() || key.size() > kMaxFieldKeyBytes)
                return false;
            for (const char c : key)
            {
                const bool known = (c >= 'a' && c <= 'z') ||
                    (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                    c == '_' || c == '-' || c == '.';
                if (!known)
                    return false;
            }
            return true;
        }

        // The banner and the separator are long runs of dashes (the banner also
        // carries the product name between them).
        bool IsRuleLine(const std::string& line)
        {
            if (line.size() < 8)
                return false;
            for (const char c : line)
            {
                if (c != '-')
                    return false;
            }
            return true;
        }

        std::string FormatLocalTimestamp(long long unixSeconds)
        {
            time_t seconds = static_cast<time_t>(unixSeconds);
            struct tm localTm = {};
#ifdef _WIN32
            if (localtime_s(&localTm, &seconds) != 0)
                return std::string();
#else
            if (localtime_r(&seconds, &localTm) == nullptr)
                return std::string();
#endif
            char buffer[32];
            snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d",
                localTm.tm_year + 1900, localTm.tm_mon + 1, localTm.tm_mday,
                localTm.tm_hour, localTm.tm_min);
            return std::string(buffer);
        }

        bool ReadFileStamp(const std::string& path, uint64_t& sizeBytes,
            long long& modifiedUnix)
        {
#ifdef _WIN32
            struct _stat64 stamp = {};
            if (_stat64(path.c_str(), &stamp) != 0)
                return false;
#else
            struct stat stamp = {};
            if (::stat(path.c_str(), &stamp) != 0)
                return false;
#endif
            sizeBytes = static_cast<uint64_t>(stamp.st_size);
            modifiedUnix = static_cast<long long>(stamp.st_mtime);
            return true;
        }

        bool ReadTextFile(const std::string& path, std::string& text)
        {
            std::ifstream file(path.c_str(), std::ios::binary);
            if (!file)
                return false;
            text.assign(std::istreambuf_iterator<char>(file),
                std::istreambuf_iterator<char>());
            if (text.size() > kMaxLicenseBytes)
                text.resize(kMaxLicenseBytes);
            return true;
        }
    } // namespace

    const PluginLicenseFile* FindPluginLicenseFile(const std::string& pluginId)
    {
        static const PluginLicenseFile kFiles[] = {
            { "imagegl", "IMAGEGL_LICENSE_FILE", "imagegl_plugin.lic" },
        };
        for (const PluginLicenseFile& file : kFiles)
        {
            if (pluginId == file.pluginId)
                return &file;
        }
        return nullptr;
    }

    PluginLicenseInfo ReadPluginLicense(const std::string& pluginModulePath,
        const PluginLicenseFile& descriptor)
    {
        PluginLicenseInfo info;

        const char* overridePath = std::getenv(descriptor.envVar);
        if (overridePath != nullptr && overridePath[0] != '\0')
        {
            info.fromEnv = true;
            info.path = overridePath;
        }
        else
        {
            info.path = DirectoryOf(pluginModulePath) + descriptor.fileName;
        }

        uint64_t sizeBytes = 0;
        long long modifiedUnix = 0;
        if (ReadFileStamp(info.path, sizeBytes, modifiedUnix))
        {
            info.sizeBytes = sizeBytes;
            info.modified = FormatLocalTimestamp(modifiedUnix);
        }

        std::string text;
        if (!ReadTextFile(info.path, text))
        {
            info.error = "license file not found: " + info.path +
                " (place " + descriptor.fileName +
                " next to the plugin DLL or set " + descriptor.envVar + ")";
            return info;
        }
        info.found = true;

        bool sawBanner = false;
        size_t position = 0;
        while (position <= text.size())
        {
            size_t newline = text.find('\n', position);
            if (newline == std::string::npos)
                newline = text.size();
            const std::string line =
                Trim(text.substr(position, newline - position));

            if (!sawBanner && line.compare(0, 3, "---") == 0)
            {
                sawBanner = true;
            }
            else if (!IsRuleLine(line))
            {
                const size_t equals = line.find('=');
                if (equals != std::string::npos && equals > 0)
                {
                    const std::string key = Trim(line.substr(0, equals));
                    if (IsFieldKey(key))
                    {
                        std::string value = Trim(line.substr(equals + 1));
                        if (value.size() > kMaxFieldValueBytes)
                            value.resize(kMaxFieldValueBytes);
                        if (key == "product")
                            info.product = value;
                        else if (key == "licensee")
                            info.licensee = value;
                        else if (key == "version")
                            info.version = value;
                        else if (key == "issued")
                            info.issued = value;
                        else if (key == "type")
                            info.type = value;
                        else if (key == "expires")
                            info.expires = value;
                    }
                }
            }

            if (newline == text.size())
                break;
            position = newline + 1;
        }

        // Nothing here is authenticated, but a file without the signed layout is
        // worth flagging: the plugin will reject it on the first INVOKE.
        if (!sawBanner)
            info.error = "no license header in " + info.path +
                "; the plugin will reject this file";
        else if (info.product.empty() && info.licensee.empty())
            info.error = "no readable fields in " + info.path +
                "; the plugin will reject this file";

        return info;
    }

} // namespace Application
