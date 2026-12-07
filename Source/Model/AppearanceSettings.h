#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include "Model/Localization.h"

namespace studiolyric
{

enum class LayoutMode : int
{
    Scrolling = 0,     // 经典多行平滑滚动（前1 + 当前超大字 + 后2）
    DualLineKtv = 1    // KTV 经典双行交替（上下两行固定视线不跳动）
};

enum class HighlightMode : int
{
    WordByWord = 0,    // 逐字精确高亮（无逐字时间戳时自动降级为行级平滑扫色）
    LineSweep = 1,     // 整行从左到右平滑扫色
    WholeLine = 2      // 整行直接全亮（无扫色，彻底避免逐字/节奏误差干扰）
};

enum class BackgroundMode : int
{
    Solid = 0,
    Gradient = 1,
    CustomImage = 2
};

struct AppearanceSettings
{
    float fontSize = 54.0f;           // 24.0f ~ 96.0f px
    float lineSpacing = 1.48f;        // 1.0f ~ 2.4f 行距倍率

    BackgroundMode backgroundMode = BackgroundMode::Gradient;
    juce::Colour backgroundColour          { 0xFF0A0D14 };
    juce::Colour backgroundSecondaryColour { 0xFF151C2C };
    juce::String backgroundImagePath;
    float backgroundDimAmount = 0.58f; // 0.15f ~ 0.90f 背景图压暗遮罩

    juce::Colour highlightColour  { 0xFF38BDF8 }; // 默认星云青蓝高对比色
    juce::Colour unsungColour     { 0xFF94A3B8 };

    LayoutMode layoutMode = LayoutMode::Scrolling;
    HighlightMode highlightMode = HighlightMode::WordByWord;
    bool mirrorHorizontal = false;
    bool showSidebar = true;
    bool showBeatCountdown = true;
    bool cleanMode = false;
    AppLanguage language = AppLanguage::Auto;

    bool isEnglish() const noexcept
    {
        return resolveIsEnglish(language);
    }

    void clamp() noexcept
    {
        fontSize = std::clamp(fontSize, 24.0f, 96.0f);
        lineSpacing = std::clamp(lineSpacing, 1.0f, 2.4f);
        backgroundDimAmount = std::clamp(backgroundDimAmount, 0.15f, 0.90f);
    }

    // 5 套录音棚精选主题预设
    static AppearanceSettings presetNebulaCyan()
    {
        AppearanceSettings s;
        s.backgroundMode = BackgroundMode::Gradient;
        s.backgroundColour = juce::Colour(0xFF090B10);
        s.backgroundSecondaryColour = juce::Colour(0xFF132033);
        s.highlightColour = juce::Colour(0xFF38BDF8);
        s.unsungColour = juce::Colour(0xFF94A3B8);
        return s;
    }

    static AppearanceSettings presetGoldenStudio()
    {
        AppearanceSettings s;
        s.backgroundMode = BackgroundMode::Gradient;
        s.backgroundColour = juce::Colour(0xFF0E1016);
        s.backgroundSecondaryColour = juce::Colour(0xFF211C14);
        s.highlightColour = juce::Colour(0xFFFFD166);
        s.unsungColour = juce::Colour(0xFF9CA3AF);
        return s;
    }

    static AppearanceSettings presetEmeraldStage()
    {
        AppearanceSettings s;
        s.backgroundMode = BackgroundMode::Gradient;
        s.backgroundColour = juce::Colour(0xFF081210);
        s.backgroundSecondaryColour = juce::Colour(0xFF102A24);
        s.highlightColour = juce::Colour(0xFF34D399);
        s.unsungColour = juce::Colour(0xFF8CA8A2);
        return s;
    }

    static AppearanceSettings presetCrimsonBooth()
    {
        AppearanceSettings s;
        s.backgroundMode = BackgroundMode::Gradient;
        s.backgroundColour = juce::Colour(0xFF100A0D);
        s.backgroundSecondaryColour = juce::Colour(0xFF28121B);
        s.highlightColour = juce::Colour(0xFFFB7185);
        s.unsungColour = juce::Colour(0xFFA899A2);
        return s;
    }

    static AppearanceSettings presetBrightDaylight()
    {
        AppearanceSettings s;
        s.backgroundMode = BackgroundMode::Solid;
        s.backgroundColour = juce::Colour(0xFFF3F6FA);
        s.backgroundSecondaryColour = juce::Colour(0xFFE2E8F0);
        s.highlightColour = juce::Colour(0xFF2563EB);
        s.unsungColour = juce::Colour(0xFF64748B);
        return s;
    }

    bool isLightTheme() const noexcept
    {
        return backgroundColour.getPerceivedBrightness() > 0.65f;
    }

    std::unique_ptr<juce::XmlElement> toXml() const
    {
        auto xml = std::make_unique<juce::XmlElement>("Appearance");
        xml->setAttribute("fontSize", static_cast<double>(fontSize));
        xml->setAttribute("lineSpacing", static_cast<double>(lineSpacing));
        xml->setAttribute("backgroundMode", static_cast<int>(backgroundMode));
        xml->setAttribute("backgroundColour", backgroundColour.toString());
        xml->setAttribute("backgroundSecondaryColour", backgroundSecondaryColour.toString());
        xml->setAttribute("backgroundImagePath", backgroundImagePath);
        xml->setAttribute("backgroundDimAmount", static_cast<double>(backgroundDimAmount));
        xml->setAttribute("highlightColour", highlightColour.toString());
        xml->setAttribute("unsungColour", unsungColour.toString());
        xml->setAttribute("layoutMode", static_cast<int>(layoutMode));
        xml->setAttribute("highlightMode", static_cast<int>(highlightMode));
        xml->setAttribute("mirrorHorizontal", mirrorHorizontal);
        xml->setAttribute("showSidebar", showSidebar);
        xml->setAttribute("showBeatCountdown", showBeatCountdown);
        xml->setAttribute("cleanMode", cleanMode);
        xml->setAttribute("language", static_cast<int>(language));
        return xml;
    }

    static AppearanceSettings fromXml(const juce::XmlElement* xml)
    {
        AppearanceSettings s;
        if (xml == nullptr)
            return s;

        s.fontSize = static_cast<float>(xml->getDoubleAttribute("fontSize", 54.0));
        s.lineSpacing = static_cast<float>(xml->getDoubleAttribute("lineSpacing", 1.48));
        s.backgroundMode = static_cast<BackgroundMode>(
            std::clamp(xml->getIntAttribute("backgroundMode", static_cast<int>(BackgroundMode::Gradient)), 0, 2));

        if (xml->hasAttribute("backgroundColour"))
            s.backgroundColour = juce::Colour::fromString(xml->getStringAttribute("backgroundColour"));
        if (xml->hasAttribute("backgroundSecondaryColour"))
            s.backgroundSecondaryColour = juce::Colour::fromString(xml->getStringAttribute("backgroundSecondaryColour"));
        if (xml->hasAttribute("backgroundImagePath"))
            s.backgroundImagePath = xml->getStringAttribute("backgroundImagePath");

        s.backgroundDimAmount = static_cast<float>(xml->getDoubleAttribute("backgroundDimAmount", 0.58));

        if (xml->hasAttribute("highlightColour"))
            s.highlightColour = juce::Colour::fromString(xml->getStringAttribute("highlightColour"));
        if (xml->hasAttribute("unsungColour"))
            s.unsungColour = juce::Colour::fromString(xml->getStringAttribute("unsungColour"));

        s.layoutMode = static_cast<LayoutMode>(
            std::clamp(xml->getIntAttribute("layoutMode", 0), 0, 1));
        s.highlightMode = static_cast<HighlightMode>(
            std::clamp(xml->getIntAttribute("highlightMode", 0), 0, 2));
        s.mirrorHorizontal = xml->getBoolAttribute("mirrorHorizontal", false);
        s.showSidebar = xml->getBoolAttribute("showSidebar", true);
        s.showBeatCountdown = xml->getBoolAttribute("showBeatCountdown", true);
        s.cleanMode = xml->getBoolAttribute("cleanMode", false);
        s.language = static_cast<AppLanguage>(
            std::clamp(xml->getIntAttribute("language", static_cast<int>(AppLanguage::Auto)), 0, 2));
        s.clamp();
        return s;
    }
};

} // namespace studiolyric
