#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <functional>
#include <memory>
#include "Model/AppearanceSettings.h"

namespace studiolyric
{

class AppearancePanel final : public juce::Component
{
public:
    explicit AppearancePanel(std::function<void(const AppearanceSettings&)> onChange);
    ~AppearancePanel() override = default;

    void setSettings(const AppearanceSettings& newSettings);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class ColourSwatchButton final : public juce::TextButton
    {
    public:
        ColourSwatchButton(const juce::String& labelText, juce::Colour initialColour);
        void setSwatchColour(juce::Colour c);
        juce::Colour getSwatchColour() const noexcept { return swatchColour; }
        void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;

    private:
        juce::Colour swatchColour;
    };

    void openColourPicker(ColourSwatchButton& button, std::function<void(juce::Colour)> applyColour);
    void openBackgroundImagePicker();
    void updateBackgroundControlStates();
    void applyLocalizedText();
    void notifyChanged();

    AppearanceSettings settings;
    std::function<void(const AppearanceSettings&)> onSettingsChanged;
    bool suppressCallbacks = false;

    // 第一行：字体大小 / 行间距 / 拍点倒数开关 / 镜像开关
    juce::Label fontSizeLabel;
    juce::Slider fontSizeSlider;
    juce::Label lineSpacingLabel;
    juce::Slider lineSpacingSlider;
    juce::ToggleButton beatCountdownToggle;
    juce::ToggleButton mirrorToggle;
    juce::TextButton langCycleBtn;

    // 第二行：背景模式（纯色/渐变/图片）+ 本地选图 + 压暗遮罩 + 颜色选择器
    juce::Label bgModeLabel;
    juce::TextButton bgSolidBtn;
    juce::TextButton bgGradBtn;
    juce::TextButton bgImageBtn;
    juce::TextButton pickImageBtn;
    juce::Slider imageDimSlider;

    ColourSwatchButton bgColourButton;
    ColourSwatchButton bgSecondaryColourButton;
    ColourSwatchButton highlightColourButton;
    ColourSwatchButton unsungColourButton;

    // 第三行：5 套录音棚精选预设主题
    juce::Label presetLabel;
    juce::TextButton presetCyanBtn;
    juce::TextButton presetGoldBtn;
    juce::TextButton presetEmeraldBtn;
    juce::TextButton presetCrimsonBtn;
    juce::TextButton presetDaylightBtn;

    std::unique_ptr<juce::FileChooser> imageChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AppearancePanel)
};

} // namespace studiolyric
