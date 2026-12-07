#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Model/LrcParser.h"

namespace studiolyric
{

inline juce::Font makeStudioFont(float height, bool bold = false)
{
#if JUCE_MAC
    return juce::Font(juce::FontOptions("PingFang SC", height, bold ? juce::Font::bold : juce::Font::plain));
#elif JUCE_WINDOWS
    return juce::Font(juce::FontOptions("Microsoft YaHei UI", height, bold ? juce::Font::bold : juce::Font::plain));
#else
    return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
#endif
}

inline float measureTextWidth(const juce::Font& font, const juce::String& text)
{
    if (text.isEmpty())
        return 0.0f;

    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText(font, text, 0.0f, 0.0f);
    return glyphs.getBoundingBox(0, -1, true).getWidth();
}

inline juce::Colour singerGroupColour(SingerGroup g, juce::Colour fallbackHighlight)
{
    switch (g)
    {
        case SingerGroup::Lead:   return juce::Colour(0xFFF59E0B); // 琥珀金
        case SingerGroup::Chorus: return juce::Colour(0xFF38BDF8); // 天青蓝
        case SingerGroup::Male:   return juce::Colour(0xFF818CF8); // 靛蓝
        case SingerGroup::Female: return juce::Colour(0xFFF472B6); // 玫红
        case SingerGroup::None:
        default:                  return fallbackHighlight;
    }
}

class StudioLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    StudioLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xFF0B0E14));
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1A212E));
        setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFF0EA5E9));
        setColour(juce::TextButton::textColourOffId, juce::Colour(0xFFD8E1EE));
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);

        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF161D29));
        setColour(juce::ComboBox::textColourId, juce::Colour(0xFFE2E8F0));
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xFF2B374B));
        setColour(juce::ComboBox::arrowColourId, juce::Colour(0xFF94A3B8));
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xFF141A24));
        setColour(juce::PopupMenu::textColourId, juce::Colour(0xFFE2E8F0));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xFF1E3A5F));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);

        setColour(juce::Slider::thumbColourId, juce::Colour(0xFF38BDF8));
        setColour(juce::Slider::trackColourId, juce::Colour(0xFF0EA5E9));
        setColour(juce::Slider::backgroundColourId, juce::Colour(0xFF232C3C));
        setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xFFE2E8F0));
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xFF121721));
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xFF2A3548));

        setColour(juce::Label::textColourId, juce::Colour(0xFFCBD5E1));
        setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xFF101620));
        setColour(juce::TextEditor::textColourId, juce::Colours::white);
        setColour(juce::TextEditor::outlineColourId, juce::Colour(0xFF38BDF8));

        setColour(juce::TableHeaderComponent::backgroundColourId, juce::Colour(0xFF141A24));
        setColour(juce::TableHeaderComponent::textColourId, juce::Colour(0xFF94A3B8));
        setColour(juce::TableHeaderComponent::outlineColourId, juce::Colour(0xFF232D3F));
        setColour(juce::ListBox::backgroundColourId, juce::Colour(0xFF0E131B));
        setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xFF36445B));
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        return makeStudioFont(std::clamp(static_cast<float>(buttonHeight) * 0.45f, 11.5f, 14.5f), false);
    }

    juce::Font getLabelFont(juce::Label& label) override
    {
        return makeStudioFont(label.getFont().getHeight(), label.getFont().isBold());
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        return makeStudioFont(12.5f, false);
    }

    juce::Font getPopupMenuFont() override
    {
        return makeStudioFont(13.0f, false);
    }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        const float corner = std::min(8.0f, bounds.getHeight() * 0.42f);
        auto base = backgroundColour;

        if (shouldDrawButtonAsDown)
            base = base.brighter(0.16f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter(0.09f);

        g.setColour(base);
        g.fillRoundedRectangle(bounds, corner);

        const auto border = button.getToggleState()
            ? juce::Colour(0xFF7DD3FC).withAlpha(0.75f)
            : juce::Colour(0xFF334155).withAlpha(0.70f);
        g.setColour(border);
        g.drawRoundedRectangle(bounds, corner, 1.0f);
    }

    void drawLinearSlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          const juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
            return;
        }

        const float trackH = 4.0f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const auto trackRect = juce::Rectangle<float>(static_cast<float>(x), cy - trackH * 0.5f, static_cast<float>(width), trackH);

        g.setColour(slider.findColour(juce::Slider::backgroundColourId));
        g.fillRoundedRectangle(trackRect, 2.0f);

        const double minVal = slider.getMinimum();
        const double maxVal = slider.getMaximum();
        float fillStart = static_cast<float>(x);
        float fillEnd = sliderPos;

        if (minVal < 0.0 && maxVal > 0.0)
        {
            const float zeroPos = slider.getPositionOfValue(0.0);
            fillStart = std::min(zeroPos, sliderPos);
            fillEnd = std::max(zeroPos, sliderPos);

            g.setColour(juce::Colour(0xFF64748B));
            g.fillRect(zeroPos - 0.75f, cy - 6.0f, 1.5f, 12.0f);
        }

        g.setColour(slider.findColour(juce::Slider::trackColourId));
        g.fillRoundedRectangle(fillStart, cy - trackH * 0.5f, std::max(0.0f, fillEnd - fillStart), trackH, 2.0f);

        const float thumbR = 6.0f;
        g.setColour(slider.findColour(juce::Slider::thumbColourId));
        g.fillEllipse(sliderPos - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f);
        g.setColour(juce::Colours::white.withAlpha(0.55f));
        g.drawEllipse(sliderPos - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f, 1.0f);
    }
};

} // namespace studiolyric
