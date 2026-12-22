#ifndef IMAGEVIEWER_APP_CONFIG_H
#define IMAGEVIEWER_APP_CONFIG_H

#include "app.h"

#define DEFAULT_FONT_SIZE 14.0f

namespace Application
{
    AppContext& GetAppContext();
    void ApplyTheme(AppTheme theme);
    AppTheme ParseTheme(const std::string& value);
    const char* ThemeName(AppTheme theme);
    void LoadConfig(AppContext* appCtx);
    void SaveConfig(const AppContext* appCtx);
    void AddRecentFileEntry(AppContext* appCtx, const std::string& path);
    void AddToRecentFiles(AppContext* appCtx, const std::string& filePath);
}

#endif
