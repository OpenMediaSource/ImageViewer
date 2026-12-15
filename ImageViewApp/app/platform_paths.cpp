#include "platform_paths.h"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <limits.h>
#include <stdlib.h>   // realpath
#elif !defined(_WIN32)
#include <limits.h>
#include <unistd.h>
#endif

namespace Platform
{
    namespace
    {
        std::string DirectoryOf(const std::string& path)
        {
            const size_t slash = path.find_last_of("\\/");
            if (slash == std::string::npos)
                return ".";
            if (slash == 0)
                return path.substr(0, 1);
            return path.substr(0, slash);
        }

        void EnsureDirectory(const std::string& path)
        {
#ifdef _WIN32
            _mkdir(path.c_str());
#else
            mkdir(path.c_str(), 0755);
#endif
        }
    }

    std::string ExecutableDir()
    {
#ifdef _WIN32
        char buffer[MAX_PATH] = {};
        const DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
        if (length > 0 && length < MAX_PATH)
            return DirectoryOf(std::string(buffer, length));
        return ".";
#elif defined(__APPLE__)
        // Two-step query: the executable path can exceed a single PATH_MAX.
        uint32_t size = 0;
        _NSGetExecutablePath(nullptr, &size);
        if (size == 0)
            return ".";
        std::string raw(size, '\0');
        if (_NSGetExecutablePath(&raw[0], &size) != 0)
            return ".";
        raw.resize(std::strlen(raw.c_str()));

        char resolved[PATH_MAX] = {};
        if (realpath(raw.c_str(), resolved) != nullptr)
            return DirectoryOf(resolved);
        return DirectoryOf(raw);
#else
        char buffer[4096] = {};
        const ssize_t length =
            readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
        if (length > 0)
            return DirectoryOf(std::string(buffer, static_cast<size_t>(length)));
        return ".";
#endif
    }

    std::string ResourceDir()
    {
#ifdef __APPLE__
        return ExecutableDir() + "/../Resources";
#else
        return ExecutableDir();
#endif
    }

    std::string ConfigDir()
    {
#ifdef __APPLE__
        const char* home = std::getenv("HOME");
        if (home != nullptr && *home != '\0')
        {
            const std::string applicationSupport =
                std::string(home) + "/Library/Application Support";
            const std::string dir = applicationSupport + "/ImageViewer";
            EnsureDirectory(applicationSupport);
            EnsureDirectory(dir);
            return dir;
        }
        return ExecutableDir();
#else
        return ".";
#endif
    }

    std::string ConfigPath(const char* name)
    {
        const std::string dir = ConfigDir();
        if (dir == ".")
            return name;
        return dir + "/" + name;
    }
}
