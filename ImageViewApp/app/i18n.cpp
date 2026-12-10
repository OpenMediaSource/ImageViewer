#include "i18n.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace i18n {

static std::unordered_map<std::string, std::string> g_translations;
static Language g_currentLang = LANG_EN;
static std::string g_basePath;

// ---- helpers ----

static std::string Trim(const std::string& s)
{
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r'))
        ++start;
    size_t end = s.size();
    while (end > start && (s[end-1] == ' ' || s[end-1] == '\t' || s[end-1] == '\r'))
        --end;
    return s.substr(start, end - start);
}

static std::string LangFileName(Language lang)
{
    switch (lang) {
    case LANG_ZH_CN: return "i18n_zh_CN.lang";
    default:         return "";
    }
}

// Try to find the .lang file: first next to executable, then CWD
static bool LoadLangFile(Language lang)
{
    const std::string fname = LangFileName(lang);
    if (fname.empty()) return false; // English has no file — fallback to keys

    g_translations.clear();

    // Try base path first, then CWD
    std::vector<std::string> paths;
    if (!g_basePath.empty())
        paths.push_back(g_basePath + "/" + fname);
    paths.push_back(fname);

    std::ifstream file;
    for (const auto& p : paths) {
        file.open(p);
        if (file.is_open()) break;
    }
    if (!file.is_open()) return false;

    std::string line;
    while (std::getline(file, line)) {
        // Strip trailing \r (Windows line endings)
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        // Use trimmed version for empty/comment check only
        std::string check = Trim(line);
        if (check.empty() || check[0] == '#')
            continue;

        // Parse from raw line — key and value must match _T() C-string exactly
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);

        // Unescape \n in both key and value (_T() compiles \n to actual newline)
        auto Unescape = [](std::string& s) {
            size_t pos = 0;
            while ((pos = s.find("\\n", pos)) != std::string::npos) {
                s.replace(pos, 2, "\n");
                pos += 1;
            }
        };
        Unescape(key);
        Unescape(val);

        // ImGui takes a widget's ID from the part of the label after "##".
        // Translations usually keep only the visible text, so re-append the
        // key's "##id" suffix: otherwise two buttons showing the same Chinese
        // text (e.g. the two "浏览" buttons in one panel) end up with the same
        // ID and trigger an ImGui ID conflict.
        const size_t keyIdSep = key.find("##");
        if (keyIdSep != std::string::npos)
        {
            const size_t valIdSep = val.find("##");
            if (valIdSep != std::string::npos)
                val.resize(valIdSep);
            val += key.substr(keyIdSep);
        }

        if (!key.empty())
            g_translations[key] = val;
    }
    return true;
}

#ifdef _WIN32
static bool IsChineseSystem()
{
    LANGID langId = GetUserDefaultUILanguage();
    WORD primary = PRIMARYLANGID(langId);
    return (primary == LANG_CHINESE);
}
#else
static bool IsChineseSystem()
{
    const char* loc = setlocale(LC_ALL, "");
    if (!loc) return false;
    return (strstr(loc, "zh_") != nullptr ||
            strstr(loc, "zh-") != nullptr ||
            strstr(loc, "zh.") != nullptr ||
            strstr(loc, "Chinese") != nullptr);
}
#endif

// ---- public API ----

void Init()
{
    // Determine executable directory for .lang file lookup
#ifdef _WIN32
    char exePath[MAX_PATH] = {};
    GetModuleFileNameA(NULL, exePath, sizeof(exePath));
    std::string full(exePath);
    size_t lastSep = full.find_last_of("\\/");
    if (lastSep != std::string::npos)
        g_basePath = full.substr(0, lastSep);
#else
    // Resolve executable directory via /proc/self/exe for reliable .lang lookup
    char buf[4096];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len != -1) {
        buf[len] = '\0';
        std::string exePath(buf);
        size_t lastSep = exePath.find_last_of("/");
        if (lastSep != std::string::npos)
            g_basePath = exePath.substr(0, lastSep);
        else
            g_basePath = ".";
    } else {
        g_basePath = ".";
    }
#endif

    if (IsChineseSystem()) {
        g_currentLang = LANG_ZH_CN;
        LoadLangFile(LANG_ZH_CN);
    } else {
        g_currentLang = LANG_EN;
    }
}

void SetLanguage(Language lang)
{
    g_currentLang = lang;
    if (lang != LANG_EN)
        LoadLangFile(lang);
    else
        g_translations.clear(); // English — use keys directly
}

Language GetLanguage()
{
    return g_currentLang;
}

const char* Translate(const char* key)
{
    if (!key || !*key) return "";
    if (g_currentLang == LANG_EN)
        return key; // English: use key as display text
    auto it = g_translations.find(key);
    if (it != g_translations.end())
        return it->second.c_str();
    return key; // fallback: return key itself
}

} // namespace i18n
