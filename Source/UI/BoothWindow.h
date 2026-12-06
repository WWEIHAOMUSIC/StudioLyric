#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "UI/KaraokeView.h"

namespace studiolyric
{

// 独立弹出式录音间纯歌词副屏窗口（控制室操作主窗，录音间副屏 60fps 零干扰同步显示）
class BoothWindow final : public juce::DocumentWindow
{
public:
    explicit BoothWindow(std::function<void()> onCloseCallback);
    ~BoothWindow() override;

    void setDocument(const LrcDocument& doc);
    void setAppearance(const AppearanceSettings& settings);
    void updatePlayback(const KaraokeRenderContext& ctx);

    void closeButtonPressed() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    class BoothContentComponent;

    std::function<void()> onClosed;
    BoothContentComponent* content = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BoothWindow)
};

} // namespace studiolyric
