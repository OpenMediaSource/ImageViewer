#ifndef IMAGEVIEWER_APP_FMT_TRANS_UTILS_H
#define IMAGEVIEWER_APP_FMT_TRANS_UTILS_H

#include <string>

namespace Application
{
    struct ImageContext;

    std::string FmtTransTrim(const std::string& s);
    std::string FmtTransFileStem(const std::string& path);
    std::string FmtTransExtension(int format);
    std::string FmtTransJoinPath(const std::string& dir,
        const std::string& name);
    std::string FmtTransNormalizePath(std::string path);
    bool FmtTransSamePath(const std::string& a, const std::string& b);
    std::string FmtTransAutoFileName(const ImageContext* imgCtx, int format);
    std::string FmtTransNormalizeFileName(const std::string& raw, int format);
    bool FmtTransFileNameValid(const std::string& name);
    bool FmtTransValidateOutput(const ImageContext* imgCtx, int format,
        std::string& outPath, std::string& error);
    std::string FmtTransFormatBytes(long long bytes);
    void FmtTransOpenFolder(const std::string& dir);
}

#endif
