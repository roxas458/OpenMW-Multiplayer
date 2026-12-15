#pragma once
#include <components/openmw-mp/CoopLanguage.hpp>
#include <components/settings/values.hpp>

namespace mwmp
{
    inline CoopLanguage coopLanguage = CoopLanguage::Automatic;
    inline bool coopRussian()
    {
        return preferRussianCoop(coopLanguage, Settings::general().mPreferredLocales.get());
    }
    inline const char* coopText(const char* english, const char* russian)
    {
        return coopRussian() ? russian : english;
    }
}
