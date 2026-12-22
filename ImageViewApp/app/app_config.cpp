#include "app_common.h"
#include "app_config.h"

namespace Application
{
    AppContext& GetAppContext()
    {
        static AppContext appContext = {};
        return appContext;
    }
    static AppContext& appContext = GetAppContext();

    // ========================================================================
    // Recent files list — in-memory; persisted via appConfig.txt (recent= keys)
    // ========================================================================
    void AddToRecentFiles(AppContext* appCtx, const std::string& filePath)
    {
        // Deduplicate: remove existing entry if present
        auto it = std::find(appCtx->recentFiles.begin(), appCtx->recentFiles.end(), filePath);
        if (it != appCtx->recentFiles.end())
            appCtx->recentFiles.erase(it);

        // Insert at front of list
        appCtx->recentFiles.insert(appCtx->recentFiles.begin(), filePath);

        // Trim to max count
        while (appCtx->recentFiles.size() > AppContext::kMaxRecentFiles)
            appCtx->recentFiles.pop_back();
    }

    // ========================================================================
    // UI theme + recent files — combined appConfig.txt persistence
    //   theme=dark|light|classic
    //   recent=<path>   (repeated; order = list order, most recent first)
    // Legacy recentFiles.txt (plain path lines) is still read on load and
    // removed after a successful save, so migration happens on first exit.
    // ========================================================================
    void ApplyTheme(AppTheme theme)
    {
        switch (theme)
        {
        case THEME_LIGHT:   ImGui::StyleColorsLight();   break;
        case THEME_CLASSIC: ImGui::StyleColorsClassic(); break;
        case THEME_DARK:
        default:            ImGui::StyleColorsDark();    break;
        }
    }

    AppTheme ParseTheme(const std::string& value)
    {
        if (value == "light")   return THEME_LIGHT;
        if (value == "classic") return THEME_CLASSIC;
        return THEME_DARK;
    }

    const char* ThemeName(AppTheme theme)
    {
        switch (theme)
        {
        case THEME_LIGHT:   return "light";
        case THEME_CLASSIC: return "classic";
        case THEME_DARK:
        default:            return "dark";
        }
    }

    // Append one recent-file entry: skip empties/duplicates, cap at max count
    void AddRecentFileEntry(AppContext* appCtx, const std::string& path)
    {
        if (path.empty())
            return;
        if (std::find(appCtx->recentFiles.begin(), appCtx->recentFiles.end(), path)
            != appCtx->recentFiles.end())
            return;
        appCtx->recentFiles.push_back(path);
        while (appCtx->recentFiles.size() > AppContext::kMaxRecentFiles)
            appCtx->recentFiles.pop_back();
    }

    // key=value config, unknown keys/values ignored (fall back to defaults)
    void LoadConfig(AppContext* appCtx)
    {
        // Settings live in a writable, CWD-independent location so a build
        // launched from Finder/Explorer keeps its theme and recent files.
        const std::string configPath = Platform::ConfigPath("appConfig.txt");
        std::ifstream file(configPath);
        if (file.is_open())
        {
            std::string line;
            while (std::getline(file, line))
            {
                size_t eq = line.find('=');
                if (eq == std::string::npos)
                    continue;
                std::string key = line.substr(0, eq);
                std::string value = line.substr(eq + 1);
                if (key == "theme")
                    appCtx->theme = ParseTheme(value);
                else if (key == "recent")
                    AddRecentFileEntry(appCtx, value);
            }
        }

        // Legacy migration: recentFiles.txt (plain path lines) may hold entries
        // not yet present in appConfig.txt — merge them in on the first run
        // after upgrading. Entries loaded above keep their position (the new
        // file wins on duplicates).
        const std::string legacyPath = Platform::ConfigPath("recentFiles.txt");
        std::ifstream legacy(legacyPath);
        if (legacy.is_open())
        {
            std::string line;
            while (std::getline(legacy, line))
                AddRecentFileEntry(appCtx, line);
        }
    }

    void SaveConfig(const AppContext* appCtx)
    {
        {
            const std::string configPath = Platform::ConfigPath("appConfig.txt");
            std::ofstream file(configPath, std::ios::trunc);
            if (!file.is_open())
                return;
            file << "theme=" << ThemeName(appCtx->theme) << "\n";
            for (const auto& path : appCtx->recentFiles)
                file << "recent=" << path << "\n";
        }
        // Remove the legacy file only after the combined save succeeded;
        // if we crashed before this point the old list is still on disk.
        std::remove(Platform::ConfigPath("recentFiles.txt").c_str());
    }

    AppTheme GetTheme()
    {
        return appContext.theme;
    }
}
