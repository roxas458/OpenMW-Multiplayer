#pragma once
#include <components/settings/values.hpp>
#include <string>

namespace mwmp
{
    inline bool coopRussian()
    {
        const auto& locales = Settings::general().mPreferredLocales.get();
        for (const auto& locale : locales)
        {
            if (locale == "ru" || locale.starts_with("ru-") || locale.starts_with("ru_")) return true;
            if (locale == "en" || locale.starts_with("en-") || locale.starts_with("en_")) return false;
        }
        return false;
    }
    inline const char* coopText(const char* english, const char* russian)
    {
        return coopRussian() ? russian : english;
    }
}
