#ifndef I18N_H
#define I18N_H

#include <string>
#include <unordered_map>

namespace i18n {

enum Language {
    LANG_EN,
    LANG_ZH_CN
};

void Init();
void SetLanguage(Language lang);
Language GetLanguage();
const char* Translate(const char* key);

} // namespace i18n

// Convenience macro for replacing hardcoded strings
#define _T(key) i18n::Translate(key)

#endif // I18N_H
