#include "app_common.h"
#include "fmt_trans_utils.h"

namespace Application
{
    // ========================================================================
    // Image Trans window helpers
    // ========================================================================
    std::string FmtTransTrim(const std::string& s)
    {
        size_t start = 0;
        while (start < s.size() && (s[start] == ' ' || s[start] == '\t'))
            ++start;
        size_t end = s.size();
        while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t'))
            --end;
        return s.substr(start, end - start);
    }

    std::string FmtTransFileStem(const std::string& path)
    {
        std::string name = ImageUtils::GetFileName(path);
        const size_t dot = name.find_last_of('.');
        if (dot != std::string::npos && dot > 0)
            name = name.substr(0, dot);
        return name;
    }

    std::string FmtTransExtension(int format)
    {
        std::vector<std::string> exts = Format::GetExtensionsFromFormat(format);
        if (!exts.empty())
            return exts.front();
        std::string name = Format::MapFormatToString(format);
        std::transform(name.begin(), name.end(), name.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return name.empty() ? std::string("bin") : name;
    }

    std::string FmtTransJoinPath(const std::string& dir,
        const std::string& name)
    {
        if (dir.empty())
            return name;
#ifdef _WIN32
        const char sep = '\\';
#else
        const char sep = '/';
#endif
        const char last = dir[dir.size() - 1];
        if (last == '/' || last == '\\')
            return dir + name;
        return dir + sep + name;
    }

    std::string FmtTransNormalizePath(std::string path)
    {
        // Collapse a leading "./" (or ".\\" on Windows) so "photo.png" and
        // ".\\photo.png" compare equal.
        for (;;)
        {
            if (path.size() >= 2 && path[0] == '.' && path[1] == '/')
                path.erase(0, 2);
#ifdef _WIN32
            else if (path.size() >= 2 && path[0] == '.' && path[1] == '\\')
                path.erase(0, 2);
#endif
            else
                break;
        }
#ifdef _WIN32
        for (char& c : path)
        {
            if (c == '/')
                c = '\\';
            c = static_cast<char>(
                std::tolower(static_cast<unsigned char>(c)));
        }
#endif
        return path;
    }

    bool FmtTransSamePath(const std::string& a, const std::string& b)
    {
        return FmtTransNormalizePath(a) == FmtTransNormalizePath(b);
    }

    std::string FmtTransAutoFileName(const ImageContext* imgCtx,
        int format)
    {
        std::string stem = FmtTransFileStem(imgCtx->path);
        if (stem.empty())
            stem = "output";
        const std::string ext = FmtTransExtension(format);
        std::string name = stem + "." + ext;
        if (FmtTransSamePath(FmtTransJoinPath(imgCtx->outDir, name),
            imgCtx->path))
            name = stem + "_converted." + ext;
        return name;
    }

    // Strip any directory component and force the selected format's extension.
    std::string FmtTransNormalizeFileName(const std::string& raw,
        int format)
    {
        std::string name = ImageUtils::GetFileName(raw);
        name = FmtTransTrim(name);
        const size_t dot = name.find_last_of('.');
        if (dot != std::string::npos && dot > 0)
            name = name.substr(0, dot);
        name = FmtTransTrim(name);
        if (name.empty())
            name = "output";
        return name + "." + FmtTransExtension(format);
    }

    bool FmtTransFileNameValid(const std::string& name)
    {
        if (name.empty())
            return false;
#ifdef _WIN32
        return name.find_first_of("<>:\"/\\|?*") == std::string::npos;
#else
        return name.find('/') == std::string::npos;
#endif
    }

    bool FmtTransValidateOutput(const ImageContext* imgCtx, int format,
        std::string& outPath, std::string& error)
    {
        outPath.clear();
        if (imgCtx->outDir.empty() || !IsDirectoryPath(imgCtx->outDir))
        {
            error = _T("Output directory does not exist");
            return false;
        }
        if (imgCtx->outFileName.empty())
        {
            error = _T("File name is empty");
            return false;
        }
        if (!FmtTransFileNameValid(imgCtx->outFileName))
        {
            error = _T("Invalid file name");
            return false;
        }
        outPath = FmtTransJoinPath(imgCtx->outDir, imgCtx->outFileName);
        if (FmtTransSamePath(outPath, imgCtx->path))
        {
            error = _T("Output path matches the source image");
            return false;
        }
        return true;
    }

    std::string FmtTransFormatBytes(long long bytes)
    {
        if (bytes < 0)
            return std::string("-");
        static const char* units[] = { "B", "KB", "MB", "GB", "TB" };
        double value = static_cast<double>(bytes);
        int unit = 0;
        while (value >= 1024.0 && unit < 4)
        {
            value /= 1024.0;
            ++unit;
        }
        char buf[64];
        if (unit == 0)
            snprintf(buf, sizeof(buf), "%lld %s", bytes, units[unit]);
        else
            snprintf(buf, sizeof(buf), "%.2f %s", value, units[unit]);
        return std::string(buf);
    }

    void FmtTransOpenFolder(const std::string& dir)
    {
        if (dir.empty())
            return;
#ifdef _WIN32
        // Paths are UTF-8; convert before handing them to the shell.
        int len = MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, nullptr, 0);
        if (len <= 0)
            return;
        std::wstring wide(static_cast<size_t>(len), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, &wide[0], len);
        ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, nullptr,
            SW_SHOWNORMAL);
#elif defined(__APPLE__)
        std::string quoted = "'";
        for (char c : dir)
        {
            if (c == '\'')
                quoted += "'\\''";
            else
                quoted += c;
        }
        quoted += "'";
        // `open` is the macOS equivalent of xdg-open.
        std::string cmd = "open " + quoted + " >/dev/null 2>&1 &";
        std::system(cmd.c_str());
#else
        std::string quoted = "'";
        for (char c : dir)
        {
            if (c == '\'')
                quoted += "'\\''";
            else
                quoted += c;
        }
        quoted += "'";
        std::string cmd = "xdg-open " + quoted + " >/dev/null 2>&1 &";
        std::system(cmd.c_str());
#endif
    }
}
