#pragma once

#include <juce_core/juce_core.h>
#include "Model/LrcParser.h"

namespace studiolyric
{

enum class AppLanguage : int
{
    Auto = 0,
    Chinese = 1,
    English = 2
};

inline bool isSystemChinese() noexcept
{
    const auto lang = juce::SystemStats::getUserLanguage().trim();
    return lang.startsWithIgnoreCase("zh");
}

inline bool resolveIsEnglish(AppLanguage lang) noexcept
{
    switch (lang)
    {
        case AppLanguage::Chinese: return false;
        case AppLanguage::English: return true;
        case AppLanguage::Auto:
        default:                   return !isSystemChinese();
    }
}

inline juce::String tr(bool isEnglish, const char* zhUtf8, const char* enText)
{
    return isEnglish ? juce::String::fromUTF8(enText)
                     : juce::String::fromUTF8(zhUtf8);
}

inline juce::String singerGroupLabel(SingerGroup g, bool isEnglish)
{
    switch (g)
    {
        case SingerGroup::Lead:   return tr(isEnglish, "主唱", "Lead");
        case SingerGroup::Chorus: return tr(isEnglish, "合唱", "Chorus");
        case SingerGroup::Male:   return tr(isEnglish, "男声", "Male");
        case SingerGroup::Female: return tr(isEnglish, "女声", "Female");
        case SingerGroup::None:
        default:                  return tr(isEnglish, "默认", "Default");
    }
}

} // namespace studiolyric
