#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Model/LrcParser.h"

namespace studiolyric
{

// 嵌入式「粘贴歌词自动清洗排版」面板（切换微信/备忘录复制也不会误关）
class PasteLyricsOverlay final : public juce::Component
{
public:
    PasteLyricsOverlay(std::function<void(LrcDocument, bool goToTapSync)> onImportCallback,
                       std::function<void()> onCancelCallback);
    ~PasteLyricsOverlay() override = default;

    // 打开面板并自动尝试读取系统剪贴板文本
    void openAndLoadClipboard();
    void setEnglish(bool en);

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void updateLivePreviewSummary();
    void applyLocalizedText();
    void commitImport(bool goToTapSync);
    PlainTextFormatOptions currentOptions() const noexcept;

    bool isEnglish = false;

    std::function<void(LrcDocument, bool)> onImport;
    std::function<void()> onCancel;

    juce::Label titleLabel;
    juce::Label subtitleLabel;
    juce::TextButton readClipboardBtn;
    juce::TextButton clearBtn;
    juce::TextEditor inputEditor;

    juce::ToggleButton splitLongLinesToggle;
    juce::ToggleButton extractNotesToggle;
    juce::Label previewStatsLabel;

    juce::TextButton importAndTapBtn;
    juce::TextButton importDirectBtn;
    juce::TextButton cancelBtn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PasteLyricsOverlay)
};

} // namespace studiolyric
