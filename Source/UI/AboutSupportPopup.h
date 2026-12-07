#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace studiolyric
{

class AboutSupportPopup final : public juce::Component
{
public:
    explicit AboutSupportPopup(bool isEnglish = false);
    ~AboutSupportPopup() override = default;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    bool isEnglish = false;
    juce::Image wechatQrImage;

    juce::Label titleLabel;
    juce::Label subtitleLabel;
    juce::Label wechatTitleLabel;
    juce::Label wechatTipLabel;

    juce::TextButton afdianBtn;
    juce::TextButton kofiBtn;
    juce::TextButton githubBtn;
    juce::TextButton copyWechatBtn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AboutSupportPopup)
};

} // namespace studiolyric
