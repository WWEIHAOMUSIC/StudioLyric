#include "BoothWindow.h"
#include "LookAndFeel.h"

namespace studiolyric
{

class BoothWindow::BoothContentComponent final : public juce::Component
{
public:
    explicit BoothContentComponent(BoothWindow& ownerWindow)
        : owner(ownerWindow),
          karaokeView(true),
          mirrorBtn(juce::String::fromUTF8("镜像 (M)")),
          pinBtn(juce::String::fromUTF8("置顶 (T)")),
          fullScreenBtn(juce::String::fromUTF8("全屏")),
          closeBtn(juce::String::fromUTF8("关闭"))
    {
        addAndMakeVisible(karaokeView);

        mirrorBtn.setClickingTogglesState(true);
        mirrorBtn.onClick = [this] {
            karaokeView.setLocalMirrorOverride(mirrorBtn.getToggleState());
        };

        pinBtn.setClickingTogglesState(true);
        pinBtn.onClick = [this] {
            owner.setAlwaysOnTop(pinBtn.getToggleState());
        };

        fullScreenBtn.onClick = [this] { toggleFullScreen(); };
        closeBtn.onClick = [this] { owner.closeButtonPressed(); };

        for (auto* btn : { &mirrorBtn, &pinBtn, &fullScreenBtn, &closeBtn })
        {
            btn->setColour(juce::TextButton::buttonColourId, juce::Colour(0xCC161E2B));
            btn->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
            btn->setAlpha(0.18f);
            addAndMakeVisible(*btn);
        }
    }

    void toggleFullScreen()
    {
        isKioskFullScreen = !isKioskFullScreen;
        juce::Desktop::getInstance().setKioskModeComponent(isKioskFullScreen ? &owner : nullptr, false);
        fullScreenBtn.setButtonText(isKioskFullScreen
                                        ? tr(isEnglish, "退出全屏", "Exit Full")
                                        : tr(isEnglish, "全屏", "Full"));
    }

    void exitFullScreenIfActive()
    {
        if (isKioskFullScreen)
            toggleFullScreen();
    }

    void toggleMirror()
    {
        mirrorBtn.setToggleState(!mirrorBtn.getToggleState(), juce::sendNotification);
    }

    void togglePin()
    {
        pinBtn.setToggleState(!pinBtn.getToggleState(), juce::sendNotification);
    }

    void setDocument(const LrcDocument& doc) { karaokeView.setDocument(doc); }
    void setAppearance(const AppearanceSettings& s)
    {
        karaokeView.setAppearance(s);
        isEnglish = s.isEnglish();
        mirrorBtn.setButtonText(tr(isEnglish, "镜像 (M)", "Mirror (M)"));
        pinBtn.setButtonText(tr(isEnglish, "置顶 (T)", "Pin (T)"));
        fullScreenBtn.setButtonText(isKioskFullScreen
                                        ? tr(isEnglish, "退出全屏", "Exit Full")
                                        : tr(isEnglish, "全屏", "Full"));
        closeBtn.setButtonText(tr(isEnglish, "关闭", "Close"));
        owner.setName(tr(isEnglish,
                         "StudioLyric · 录音间纯歌词副屏（双击全屏）",
                         "StudioLyric · Vocal Booth Display (Double-Click Fullscreen)"));
    }

    void updatePlayback(const KaraokeRenderContext& ctx)
    {
        karaokeView.updatePlayback(ctx);

        // 鼠标移近右上角时才显现控制胶囊，平时极低透明度防歌手分心
        const auto localMouse = getMouseXYRelative();
        const bool nearControls = localMouse.y >= 0 && localMouse.y < 70 && localMouse.x > getWidth() - 360;
        const float targetAlpha = nearControls ? 0.92f : 0.14f;

        for (auto* btn : { &mirrorBtn, &pinBtn, &fullScreenBtn, &closeBtn })
        {
            if (std::abs(btn->getAlpha() - targetAlpha) > 0.01f)
                btn->setAlpha(targetAlpha);
        }
    }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        toggleFullScreen();
    }

    void resized() override
    {
        karaokeView.setBounds(getLocalBounds());

        auto topRight = juce::Rectangle<int>(getWidth() - 318, 12, 306, 28);
        mirrorBtn.setBounds(topRight.removeFromLeft(74));
        topRight.removeFromLeft(6);
        pinBtn.setBounds(topRight.removeFromLeft(74));
        topRight.removeFromLeft(6);
        fullScreenBtn.setBounds(topRight.removeFromLeft(74));
        topRight.removeFromLeft(6);
        closeBtn.setBounds(topRight);
    }

private:
    BoothWindow& owner;
    KaraokeView karaokeView;
    bool isKioskFullScreen = false;
    bool isEnglish = false;

    juce::TextButton mirrorBtn;
    juce::TextButton pinBtn;
    juce::TextButton fullScreenBtn;
    juce::TextButton closeBtn;
};

BoothWindow::BoothWindow(std::function<void()> onCloseCallback)
    : juce::DocumentWindow(juce::String::fromUTF8("StudioLyric · 录音间纯歌词副屏（双击全屏）"),
                           juce::Colour(0xFF0A0D14),
                           juce::DocumentWindow::minimiseButton | juce::DocumentWindow::maximiseButton | juce::DocumentWindow::closeButton),
      onClosed(std::move(onCloseCallback))
{
    setUsingNativeTitleBar(true);
    setResizable(true, true);
    setResizeLimits(520, 320, 3840, 2160);

    content = new BoothContentComponent(*this);
    setContentOwned(content, false);
    centreWithSize(1024, 620);
    setVisible(true);
}

BoothWindow::~BoothWindow()
{
    if (content != nullptr)
        content->exitFullScreenIfActive();
}

void BoothWindow::setDocument(const LrcDocument& doc)
{
    if (content != nullptr)
        content->setDocument(doc);
}

void BoothWindow::setAppearance(const AppearanceSettings& settings)
{
    if (content != nullptr)
        content->setAppearance(settings);
}

void BoothWindow::updatePlayback(const KaraokeRenderContext& ctx)
{
    if (content != nullptr)
        content->updatePlayback(ctx);
}

void BoothWindow::closeButtonPressed()
{
    if (content != nullptr)
        content->exitFullScreenIfActive();

    if (onClosed)
        onClosed();
}

bool BoothWindow::keyPressed(const juce::KeyPress& key)
{
    if (content == nullptr)
        return false;

    if (key == juce::KeyPress::escapeKey)
    {
        content->exitFullScreenIfActive();
        return true;
    }
    if (key.getTextCharacter() == 'm' || key.getTextCharacter() == 'M')
    {
        content->toggleMirror();
        return true;
    }
    if (key.getTextCharacter() == 't' || key.getTextCharacter() == 'T')
    {
        content->togglePin();
        return true;
    }
    return false;
}

} // namespace studiolyric
