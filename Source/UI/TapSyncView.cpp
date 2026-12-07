#include "TapSyncView.h"
#include "Model/Localization.h"
#include "UI/LookAndFeel.h"

#include <algorithm>

namespace studiolyric
{

TapSyncView::TapSyncView(std::function<void(LrcDocument)> onDocumentUpdated,
                         std::function<void()> onDoneAndSing,
                         std::function<void()> onRequestPaste,
                         std::function<double()> getBasePlayTimeCallback)
    : onDocChanged(std::move(onDocumentUpdated)),
      onFinish(std::move(onDoneAndSing)),
      onOpenPaste(std::move(onRequestPaste)),
      getCurrentBaseTime(std::move(getBasePlayTimeCallback)),
      pasteBtn(juce::String::fromUTF8("粘贴纯文本")),
      resetBtn(juce::String::fromUTF8("重置打点")),
      finishBtn(juce::String::fromUTF8("完成去演唱 ✓")),
      tapBtn(juce::String::fromUTF8("敲点当前句  (空格 / 回车)")),
      markEndBtn(juce::String::fromUTF8("标记上句结束 / 进间奏  (E)")),
      undoBtn(juce::String::fromUTF8("撤销上一拍  (退格 / Z)")),
      lineList("TapLineList", this)
{
    setWantsKeyboardFocus(true);

    clockLabel.setFont(makeStudioFont(14.0f, true));
    clockLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF38BDF8));
    addAndMakeVisible(clockLabel);

    progressLabel.setFont(makeStudioFont(13.0f, false));
    progressLabel.setColour(juce::Label::textColourId, juce::Colour(0xFFCBD5E1));
    addAndMakeVisible(progressLabel);

    compLabel.setText(juce::String::fromUTF8("反应提前补偿:"), juce::dontSendNotification);
    compLabel.setFont(makeStudioFont(12.0f, false));
    compLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(compLabel);

    compCombo.addItem("0 ms", 1);
    compCombo.addItem("-100 ms", 2);
    compCombo.addItem(juce::String::fromUTF8("-150 ms (推荐)"), 3);
    compCombo.addItem("-200 ms", 4);
    compCombo.setSelectedId(3, juce::dontSendNotification);
    compCombo.setTooltip(juce::String::fromUTF8("自动抵消人耳听到再按键的反应延迟，让敲点精准贴拍"));
    addAndMakeVisible(compCombo);

    pasteBtn.onClick = [this] {
        if (onOpenPaste)
            onOpenPaste();
    };
    addAndMakeVisible(pasteBtn);

    resetBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF4B1F27));
    resetBtn.onClick = [this] { resetAllTimestamps(); };
    addAndMakeVisible(resetBtn);

    finishBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF059669));
    finishBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    finishBtn.onClick = [this] {
        if (onFinish)
            onFinish();
    };
    addAndMakeVisible(finishBtn);

    tapBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF0284C7));
    tapBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    tapBtn.onClick = [this] { tapCurrentLine(); };
    addAndMakeVisible(tapBtn);

    markEndBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E3A5F));
    markEndBtn.onClick = [this] { markPreviousLineEnd(); };
    addAndMakeVisible(markEndBtn);

    undoBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF283548));
    undoBtn.onClick = [this] { undoLastTap(); };
    addAndMakeVisible(undoBtn);

    lineList.setRowHeight(30);
    lineList.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xFF101520));
    lineList.setOutlineThickness(1);
    lineList.setColour(juce::ListBox::outlineColourId, juce::Colour(0xFF232C3C));
    addAndMakeVisible(lineList);
    applyLocalizedText();
}

void TapSyncView::setEnglish(bool en)
{
    isEnglish = en;
    applyLocalizedText();
    updateLiveClock(liveBaseTimeSec, liveIsPlaying, liveHasHost);
    repaint();
}

void TapSyncView::applyLocalizedText()
{
    pasteBtn.setButtonText(tr(isEnglish, "粘贴纯文本", "Paste Text"));
    resetBtn.setButtonText(tr(isEnglish, "重置打点", "Reset"));
    finishBtn.setButtonText(tr(isEnglish, "完成去演唱 ✓", "Done & Sing ✓"));
    tapBtn.setButtonText(tr(isEnglish, "敲点当前句  (空格 / 回车)", "Tap Current Line  (Space / Enter)"));
    markEndBtn.setButtonText(tr(isEnglish, "标记上句结束 / 进间奏  (E)", "Mark Prev End / Interlude  (E)"));
    undoBtn.setButtonText(tr(isEnglish, "撤销上一拍  (退格 / Z)", "Undo Last Tap  (Backspace / Z)"));
    compLabel.setText(tr(isEnglish, "反应提前补偿:", "Latency Comp:"), juce::dontSendNotification);
    compCombo.setTooltip(tr(isEnglish, "自动抵消人耳听到再按键的反应延迟，让敲点精准贴拍",
                                       "Compensates human reaction time so taps land right on the beat"));

    const int prevSel = compCombo.getSelectedId();
    compCombo.clear(juce::dontSendNotification);
    compCombo.addItem("0 ms", 1);
    compCombo.addItem("-100 ms", 2);
    compCombo.addItem(tr(isEnglish, "-150 ms (推荐)", "-150 ms (Rec)"), 3);
    compCombo.addItem("-200 ms", 4);
    compCombo.setSelectedId(prevSel > 0 ? prevSel : 3, juce::dontSendNotification);
}

void TapSyncView::setDocument(const LrcDocument& doc)
{
    document = doc;
    syncCursorToFirstUntimed();
    lineList.updateContent();
    repaint();
}

void TapSyncView::syncCursorToFirstUntimed()
{
    if (document.lines.empty())
    {
        cursorIndex = 0;
        return;
    }

    for (int i = 0; i < static_cast<int>(document.lines.size()); ++i)
    {
        if (!document.lines[static_cast<size_t>(i)].hasTimestamp)
        {
            cursorIndex = i;
            lineList.scrollToEnsureRowIsOnscreen(cursorIndex);
            return;
        }
    }
    cursorIndex = std::clamp(cursorIndex, 0, static_cast<int>(document.lines.size()));
}

void TapSyncView::updateLiveClock(double currentBaseTimeSec, bool isPlaying, bool hasHostSync)
{
    liveBaseTimeSec = currentBaseTimeSec;
    liveIsPlaying = isPlaying;
    liveHasHost = hasHostSync;

    juce::String clk = LrcParser::formatTimestamp(currentBaseTimeSec, false);
    clk << "  ·  " << (hasHostSync
                           ? (isPlaying ? tr(isEnglish, "宿主播放中", "DAW Playing") : tr(isEnglish, "等待宿主播放", "DAW Stopped"))
                           : (isPlaying ? tr(isEnglish, "试播中", "Playing") : tr(isEnglish, "点击底部试播", "Press Play")));
    clockLabel.setText(clk, juce::dontSendNotification);

    int timedCount = 0;
    for (const auto& l : document.lines)
        if (l.hasTimestamp && l.timeSeconds >= 0.0)
            ++timedCount;

    progressLabel.setText(
        isEnglish
            ? ("Tapped " + juce::String(timedCount) + " / " + juce::String(document.lines.size()))
            : (juce::String::fromUTF8("已打点 ") + juce::String(timedCount) + " / " + juce::String(document.lines.size()) + juce::String::fromUTF8(" 句")),
        juce::dontSendNotification);
}

double TapSyncView::getReactionCompensationSec() const noexcept
{
    switch (compCombo.getSelectedId())
    {
        case 1: return 0.0;
        case 2: return 0.10;
        case 3: return 0.15;
        case 4: return 0.20;
        default: return 0.15;
    }
}

void TapSyncView::tapCurrentLine()
{
    if (cursorIndex < 0 || cursorIndex >= static_cast<int>(document.lines.size()))
        return;

    const double nowSec = getCurrentBaseTime ? getCurrentBaseTime() : liveBaseTimeSec;
    const double stamped = std::max(0.0, nowSec - getReactionCompensationSec());

    auto& line = document.lines[static_cast<size_t>(cursorIndex)];
    line.timeSeconds = stamped;
    line.endSeconds = -1.0;
    line.hasTimestamp = true;
    line.words.clear();

    // 更新格式标识
    document.detectedFormat = juce::String::fromUTF8("标准 LRC");

    ++cursorIndex;
    commitAndNotify();

    if (cursorIndex < static_cast<int>(document.lines.size()))
        lineList.scrollToEnsureRowIsOnscreen(cursorIndex);
}

void TapSyncView::markPreviousLineEnd()
{
    const int prevIdx = cursorIndex - 1;
    if (prevIdx < 0 || prevIdx >= static_cast<int>(document.lines.size()))
        return;

    auto& prevLine = document.lines[static_cast<size_t>(prevIdx)];
    if (!prevLine.hasTimestamp)
        return;

    const double nowSec = getCurrentBaseTime ? getCurrentBaseTime() : liveBaseTimeSec;
    prevLine.endSeconds = std::max(prevLine.timeSeconds + 0.25, nowSec);
    commitAndNotify();
}

void TapSyncView::undoLastTap()
{
    if (document.lines.empty())
        return;

    if (cursorIndex > 0)
        --cursorIndex;

    auto& line = document.lines[static_cast<size_t>(cursorIndex)];
    line.hasTimestamp = false;
    line.timeSeconds = -1.0;
    line.endSeconds = -1.0;
    line.words.clear();

    commitAndNotify();
    lineList.scrollToEnsureRowIsOnscreen(cursorIndex);
}

void TapSyncView::resetAllTimestamps()
{
    for (auto& l : document.lines)
    {
        l.hasTimestamp = false;
        l.timeSeconds = -1.0;
        l.endSeconds = -1.0;
        l.words.clear();
    }
    document.detectedFormat = juce::String::fromUTF8("纯文本(待敲点)");
    cursorIndex = 0;
    commitAndNotify();
    lineList.scrollToEnsureRowIsOnscreen(0);
}

void TapSyncView::commitAndNotify()
{
    lineList.updateContent();
    lineList.repaint();
    repaint();

    if (onDocChanged)
        onDocChanged(document);
}

bool TapSyncView::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
    {
        tapCurrentLine();
        return true;
    }

    if (key == juce::KeyPress::backspaceKey || key.getTextCharacter() == 'z' || key.getTextCharacter() == 'Z')
    {
        undoLastTap();
        return true;
    }

    if (key.getTextCharacter() == 'e' || key.getTextCharacter() == 'E')
    {
        markPreviousLineEnd();
        return true;
    }

    if (key == juce::KeyPress::upKey && cursorIndex > 0)
    {
        --cursorIndex;
        lineList.scrollToEnsureRowIsOnscreen(cursorIndex);
        lineList.repaint();
        repaint();
        return true;
    }

    if (key == juce::KeyPress::downKey && cursorIndex + 1 < static_cast<int>(document.lines.size()))
    {
        ++cursorIndex;
        lineList.scrollToEnsureRowIsOnscreen(cursorIndex);
        lineList.repaint();
        repaint();
        return true;
    }

    return false;
}

int TapSyncView::getNumRows()
{
    return static_cast<int>(document.lines.size());
}

void TapSyncView::paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(document.lines.size()))
        return;

    const auto& l = document.lines[static_cast<size_t>(rowNumber)];
    const bool isCursor = (rowNumber == cursorIndex);

    if (isCursor)
        g.fillAll(juce::Colour(0xFF1A365D));
    else
        g.fillAll((rowNumber % 2 == 0) ? juce::Colour(0xFF101520) : juce::Colour(0xFF141B27));

    g.setColour(juce::Colour(0xFF1E293B));
    g.drawHorizontalLine(height - 1, 0.0f, static_cast<float>(width));

    const auto timeBadge = l.hasTimestamp
        ? LrcParser::formatTimestamp(l.timeSeconds, false)
        : juce::String("--:--.--");

    g.setFont(makeStudioFont(11.5f, isCursor));
    g.setColour(l.hasTimestamp ? juce::Colour(0xFF34D399) : (isCursor ? juce::Colour(0xFFFFD166) : juce::Colour(0xFF64748B)));
    g.drawText(timeBadge, 8, 0, 62, height, juce::Justification::centredLeft, false);

    g.setFont(makeStudioFont(12.5f, isCursor));
    g.setColour(isCursor ? juce::Colours::white : juce::Colour(0xFFCBD5E1));
    g.drawText(l.text, 74, 0, width - 82, height, juce::Justification::centredLeft, true);
}

void TapSyncView::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < static_cast<int>(document.lines.size()))
    {
        cursorIndex = row;
        lineList.repaint();
        repaint();
        grabKeyboardFocus();
    }
}

void TapSyncView::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF0B0F17));

    // 顶部控制条背景
    g.setColour(juce::Colour(0xFF131924));
    g.fillRect(0, 0, getWidth(), 44);
    g.setColour(juce::Colour(0xFF232C3C));
    g.drawHorizontalLine(43, 0.0f, static_cast<float>(getWidth()));

    const int listW = (getWidth() >= 820) ? 280 : 0;
    auto stage = getLocalBounds().withTrimmedTop(44).withTrimmedRight(listW).withTrimmedBottom(92).reduced(24, 16).toFloat();

    if (document.lines.empty())
    {
        g.setColour(juce::Colour(0xFF94A3B8));
        g.setFont(makeStudioFont(20.0f, true));
        g.drawText(tr(isEnglish,
                      "暂无歌词  ·  点击右上角「粘贴纯文本」粘贴原创歌词",
                      "No lyrics yet  ·  Click 'Paste Text' at top-right to load lyrics"),
                   stage, juce::Justification::centred, true);
        return;
    }

    // 1. 上一句（已敲点）
    auto prevRect = stage.removeFromTop(stage.getHeight() * 0.24f);
    if (cursorIndex - 1 >= 0 && cursorIndex - 1 < static_cast<int>(document.lines.size()))
    {
        const auto& prev = document.lines[static_cast<size_t>(cursorIndex - 1)];
        juce::String prevHeader = tr(isEnglish, "✓ 已打点  ", "✓ Tapped  ");
        prevHeader << (prev.hasTimestamp ? LrcParser::formatTimestamp(prev.timeSeconds, false) : juce::String("--:--"));
        if (prev.endSeconds > prev.timeSeconds)
            prevHeader << tr(isEnglish, "  →  句尾 ", "  →  End ") << LrcParser::formatTimestamp(prev.endSeconds, false);

        g.setFont(makeStudioFont(12.5f, true));
        g.setColour(juce::Colour(0xFF34D399).withAlpha(0.85f));
        g.drawText(prevHeader, prevRect.removeFromTop(20.0f), juce::Justification::centred, false);

        g.setFont(makeStudioFont(20.0f, false));
        g.setColour(juce::Colour(0xFF94A3B8).withAlpha(0.70f));
        g.drawText(prev.text, prevRect, juce::Justification::centred, true);
    }

    // 2. 当前待敲点大卡片
    auto curRect = stage.removeFromTop(stage.getHeight() * 0.56f).reduced(8.0f, 6.0f);
    const bool allDone = (cursorIndex >= static_cast<int>(document.lines.size()));

    g.setColour(allDone ? juce::Colour(0xFF0D281F) : juce::Colour(0xFF132238));
    g.fillRoundedRectangle(curRect, 16.0f);
    g.setColour(allDone ? juce::Colour(0xFF34D399) : juce::Colour(0xFF38BDF8));
    g.drawRoundedRectangle(curRect, 16.0f, 2.0f);

    if (allDone)
    {
        g.setFont(makeStudioFont(26.0f, true));
        g.setColour(juce::Colour(0xFF34D399));
        g.drawText(tr(isEnglish,
                      "🎉 全部歌词已打点完成！点击右上角「完成去演唱」",
                      "🎉 All lines synced! Click 'Done & Sing ✓' at top-right"),
                   curRect.reduced(20.0f), juce::Justification::centred, true);
    }
    else
    {
        const auto& cur = document.lines[static_cast<size_t>(cursorIndex)];
        auto inner = curRect.reduced(20.0f, 14.0f);

        juce::String badge = isEnglish
            ? (juce::String::fromUTF8("👉 Next Tap · Line ") + juce::String(cursorIndex + 1))
            : (juce::String::fromUTF8("👉 即将敲点  第 ") + juce::String(cursorIndex + 1) + juce::String::fromUTF8(" 句"));
        if (cur.section.isNotEmpty())
            badge << "  ·  " << cur.section;
        if (cur.group != SingerGroup::None)
            badge << "  ·  " << singerGroupLabel(cur.group, isEnglish);

        g.setFont(makeStudioFont(13.5f, true));
        g.setColour(juce::Colour(0xFF7DD3FC));
        g.drawText(badge, inner.removeFromTop(24.0f), juce::Justification::centred, true);

        g.setFont(makeStudioFont(34.0f, true));
        g.setColour(juce::Colours::white);
        g.drawText(cur.text, inner, juce::Justification::centred, true);
    }

    // 3. 下一句预告
    auto nextRect = stage;
    if (cursorIndex + 1 < static_cast<int>(document.lines.size()))
    {
        const auto& nxt = document.lines[static_cast<size_t>(cursorIndex + 1)];
        g.setFont(makeStudioFont(12.0f, false));
        g.setColour(juce::Colour(0xFF64748B));
        g.drawText(tr(isEnglish, "下一句预告", "UP NEXT"), nextRect.removeFromTop(18.0f), juce::Justification::centred, false);

        g.setFont(makeStudioFont(20.0f, false));
        g.setColour(juce::Colour(0xFF94A3B8));
        g.drawText(nxt.text, nextRect, juce::Justification::centred, true);
    }
}

void TapSyncView::resized()
{
    auto area = getLocalBounds();

    // 顶部条
    auto topBar = area.removeFromTop(44).reduced(12, 8);
    clockLabel.setBounds(topBar.removeFromLeft(195));
    topBar.removeFromLeft(8);
    progressLabel.setBounds(topBar.removeFromLeft(116));

    finishBtn.setBounds(topBar.removeFromRight(106));
    topBar.removeFromRight(6);
    resetBtn.setBounds(topBar.removeFromRight(72));
    topBar.removeFromRight(6);
    pasteBtn.setBounds(topBar.removeFromRight(84));
    topBar.removeFromRight(10);

    if (topBar.getWidth() >= 190)
    {
        compLabel.setVisible(true);
        compCombo.setVisible(true);
        compCombo.setBounds(topBar.removeFromRight(118));
        topBar.removeFromRight(4);
        compLabel.setBounds(topBar.removeFromRight(84));
    }
    else
    {
        compLabel.setVisible(false);
        compCombo.setVisible(false);
    }

    // 右侧列表
    const bool showList = (getWidth() >= 820);
    lineList.setVisible(showList);
    if (showList)
        lineList.setBounds(area.removeFromRight(280).reduced(6, 8));

    // 底部敲点操作大按钮行
    auto btnArea = area.removeFromBottom(86).reduced(24, 14);
    const int sideW = std::min(190, btnArea.getWidth() / 4);
    undoBtn.setBounds(btnArea.removeFromLeft(sideW));
    btnArea.removeFromLeft(10);
    markEndBtn.setBounds(btnArea.removeFromRight(sideW + 24));
    btnArea.removeFromRight(10);
    tapBtn.setBounds(btnArea);
}

} // namespace studiolyric
