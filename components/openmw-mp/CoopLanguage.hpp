#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace mwmp
{
    enum class CoopLanguage : unsigned { Automatic, Russian, English };
    inline bool validCoopLanguage(int value) { return value >= 0 && value <= 2; }
    inline std::string localeLanguage(std::string_view locale)
    {
        const auto first = locale.find_first_not_of(" \t");
        if (first == std::string_view::npos) return {};
        locale.remove_prefix(first);
        const auto end = locale.find_first_of("-_.@ \t");
        std::string language(locale.substr(0, end));
        for (auto& ch : language)
            if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        return language;
    }
    inline bool preferRussianCoop(CoopLanguage selection, const std::vector<std::string>& locales)
    {
        if (selection != CoopLanguage::Automatic) return selection == CoopLanguage::Russian;
        for (const auto& locale : locales)
        {
            const auto language = localeLanguage(locale);
            if (language == "ru") return true;
            if (language == "en") return false;
        }
        return false;
    }
}
