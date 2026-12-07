#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Model/LrcParser.h"

namespace studiolyric
{

// 原创歌曲极速「边听边敲点打轴 (Tap-to-Sync)」工作台
class TapSyncView final : public juce::Component,
                          private juce::ListBoxModel
{
public:
    TapSyncView(std::function<void(LrcDocument)> onDocumentUpdated,
                std::function<void()> onDoneAndSing,
                std::function<void()> onRequestPaste,
                std::function<double()> getBasePlayTimeCallback);
    ~TapSyncView() override = default;

    void setDocument(const LrcDocument& doc);
    void setEnglish(bool en);
    void updateLiveClock(double currentBaseTimeSec, bool isPlaying, bool hasHostSync);

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    int getNumRows() override;
    void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;

    void tapCurrentLine();
    void markPreviousLineEnd();
    void undoLastTap();
    void resetAllTimestamps();
    double getReactionCompensationSec() const noexcept;
    void syncCursorToFirstUntimed();
    void applyLocalizedText();
    void commitAndNotify();

    LrcDocument document;
    int cursorIndex = 0;
    double liveBaseTimeSec = 0.0;
    bool liveIsPlaying = false;
    bool liveHasHost = false;
    bool isEnglish = false;

    std::function<void(LrcDocument)> onDocChanged;
    std::function<void()> onFinish;
    std::function<void()> onOpenPaste;
    std::function<double()> getCurrentBaseTime;

    // 顶部条
    juce::Label clockLabel;
    juce::Label progressLabel;
    juce::Label compLabel;
    juce::ComboBox compCombo;
    juce::TextButton pasteBtn;
    juce::TextButton resetBtn;
    juce::TextButton finishBtn;

    // 中央打点动作大按钮
    juce::TextButton tapBtn;
    juce::TextButton markEndBtn;
    juce::TextButton undoBtn;

    // 右侧全词列表（可点击任意行重敲）
    juce::ListBox lineList;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TapSyncView)
};

} // namespace studiolyric
