#include "PasteLyricsOverlay.h"
#include "Model/Localization.h"
#include "UI/LookAndFeel.h"

namespace studiolyric
{

PasteLyricsOverlay::PasteLyricsOverlay(std::function<void(LrcDocument, bool)> onImportCallback,
                                       std::function<void()> onCancelCallback)
    : onImport(std::move(onImportCallback)),
      onCancel(std::move(onCancelCallback)),
      readClipboardBtn(juce::String::fromUTF8("读取剪贴板")),
      clearBtn(juce::String::fromUTF8("清空")),
      splitLongLinesToggle(juce::String::fromUTF8("智能长句断行（适合大屏阅读）")),
      extractNotesToggle(juce::String::fromUTF8("提取括号唱法批注（如：气声/渐强）")),
      importAndTapBtn(juce::String::fromUTF8("整理导入 → 去敲点打轴")),
      importDirectBtn(juce::String::fromUTF8("整理导入 → 直接提词")),
      cancelBtn(juce::String::fromUTF8("取消"))
{
    setWantsKeyboardFocus(true);

    titleLabel.setText(juce::String::fromUTF8("粘贴歌词 · 智能自动排版整理"), juce::dontSendNotification);
    titleLabel.setFont(makeStudioFont(17.0f, true));
    titleLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(titleLabel);

    subtitleLabel.setText(
        juce::String::fromUTF8("支持直接粘贴微信/文档纯文本，自动识别主歌/副歌段落、主唱/合唱分组与去空行（也兼容带时间轴 LRC/SRT）"),
        juce::dontSendNotification);
    subtitleLabel.setFont(makeStudioFont(12.0f, false));
    subtitleLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
    addAndMakeVisible(subtitleLabel);

    readClipboardBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E3A5F));
    readClipboardBtn.onClick = [this] {
        const auto clip = juce::SystemClipboard::getTextFromClipboard();
        if (clip.isNotEmpty())
        {
            inputEditor.setText(clip, true);
            updateLivePreviewSummary();
        }
    };
    addAndMakeVisible(readClipboardBtn);

    clearBtn.onClick = [this] {
        inputEditor.clear();
        updateLivePreviewSummary();
    };
    addAndMakeVisible(clearBtn);

    inputEditor.setMultiLine(true, true);
    inputEditor.setReturnKeyStartsNewLine(true);
    inputEditor.setScrollbarsShown(true);
    inputEditor.setFont(makeStudioFont(14.0f, false));
    inputEditor.setTextToShowWhenEmpty(
        juce::String::fromUTF8("在此按 Cmd+V 粘贴歌词文本...\n\n示例：\n主歌\n主唱：今天风有点凉（气声）\n推开录音棚的门准备开唱\n\n副歌\n合唱：把最真实的旋律留在这里"),
        juce::Colour(0xFF475569));
    inputEditor.onTextChange = [this] { updateLivePreviewSummary(); };
    addAndMakeVisible(inputEditor);

    splitLongLinesToggle.setToggleState(true, juce::dontSendNotification);
    splitLongLinesToggle.onClick = [this] { updateLivePreviewSummary(); };
    addAndMakeVisible(splitLongLinesToggle);

    extractNotesToggle.setToggleState(true, juce::dontSendNotification);
    extractNotesToggle.onClick = [this] { updateLivePreviewSummary(); };
    addAndMakeVisible(extractNotesToggle);

    previewStatsLabel.setFont(makeStudioFont(12.5f, true));
    previewStatsLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF38BDF8));
    previewStatsLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(previewStatsLabel);

    importAndTapBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF0284C7));
    importAndTapBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    importAndTapBtn.onClick = [this] { commitImport(true); };
    addAndMakeVisible(importAndTapBtn);

    importDirectBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E293B));
    importDirectBtn.onClick = [this] { commitImport(false); };
    addAndMakeVisible(importDirectBtn);

    cancelBtn.onClick = [this] {
        if (onCancel)
            onCancel();
    };
    addAndMakeVisible(cancelBtn);

    applyLocalizedText();
    updateLivePreviewSummary();
}

void PasteLyricsOverlay::setEnglish(bool en)
{
    isEnglish = en;
    applyLocalizedText();
    updateLivePreviewSummary();
}

void PasteLyricsOverlay::applyLocalizedText()
{
    titleLabel.setText(tr(isEnglish, "粘贴歌词 · 智能自动排版整理", "Smart Paste · Auto-Format Lyrics"),
                       juce::dontSendNotification);
    subtitleLabel.setText(
        tr(isEnglish,
           "支持直接粘贴微信/文档纯文本，自动识别主歌/副歌段落、主唱/合唱分组与去空行（也兼容带时间轴 LRC/SRT）",
           "Paste plain text or LRC/SRT — auto-cleans blank lines, detects Verse/Chorus, singer roles & vocal cues"),
        juce::dontSendNotification);

    readClipboardBtn.setButtonText(tr(isEnglish, "读取剪贴板", "Clipboard"));
    clearBtn.setButtonText(tr(isEnglish, "清空", "Clear"));
    splitLongLinesToggle.setButtonText(tr(isEnglish, "智能长句断行（适合大屏阅读）", "Auto-split long phrases"));
    extractNotesToggle.setButtonText(tr(isEnglish, "提取括号唱法批注（如：气声/渐强）", "Extract parenthetical cues"));
    importAndTapBtn.setButtonText(tr(isEnglish, "整理导入 → 去敲点打轴", "Import → Tap-to-Sync"));
    importDirectBtn.setButtonText(tr(isEnglish, "整理导入 → 直接提词", "Import → Sing Now"));
    cancelBtn.setButtonText(tr(isEnglish, "取消", "Cancel"));

    inputEditor.setTextToShowWhenEmpty(
        tr(isEnglish,
           "在此按 Cmd+V 粘贴歌词文本...\n\n示例：\n主歌\n主唱：今天风有点凉（气声）\n推开录音棚的门准备开唱\n\n副歌\n合唱：把最真实的旋律留在这里",
           "Press Cmd+V to paste lyrics here...\n\nExample:\nVerse 1\nLead: Walking through the quiet midnight rain (whisper)\nReady for the vocal booth take\n\nChorus\nChorus: Hold onto the melody tonight"),
        juce::Colour(0xFF475569));
}

void PasteLyricsOverlay::openAndLoadClipboard()
{
    const auto clip = juce::SystemClipboard::getTextFromClipboard().trim();
    if (clip.isNotEmpty() && inputEditor.getText().trim().isEmpty())
        inputEditor.setText(clip, false);

    updateLivePreviewSummary();
    setVisible(true);
    toFront(true);
    inputEditor.grabKeyboardFocus();
}

PlainTextFormatOptions PasteLyricsOverlay::currentOptions() const noexcept
{
    PlainTextFormatOptions opts;
    opts.autoSplitLongLines = splitLongLinesToggle.getToggleState();
    opts.maxCharsPerLine = 18;
    opts.extractParentheticalNotes = extractNotesToggle.getToggleState();
    return opts;
}

void PasteLyricsOverlay::updateLivePreviewSummary()
{
    const auto raw = inputEditor.getText();
    if (raw.trim().isEmpty())
    {
        previewStatsLabel.setText(tr(isEnglish, "等待粘贴文本...", "Waiting for text..."), juce::dontSendNotification);
        importAndTapBtn.setEnabled(false);
        importDirectBtn.setEnabled(false);
        return;
    }

    const auto doc = LrcParser::parseAndFormatPlainText(raw, currentOptions());
    int sectionCount = 0;
    int groupCount = 0;
    for (const auto& l : doc.lines)
    {
        if (l.section.isNotEmpty())
            ++sectionCount;
        if (l.group != SingerGroup::None)
            ++groupCount;
    }

    juce::String summary;
    if (isEnglish)
    {
        summary << doc.lines.size() << " lines";
        if (sectionCount > 0)
            summary << " · " << sectionCount << " sec";
        if (groupCount > 0)
            summary << " · " << groupCount << " roles";
        if (doc.hasAnyTimedLine())
            summary << " (Timed)";
    }
    else
    {
        summary << juce::String::fromUTF8("识别 ") << doc.lines.size() << juce::String::fromUTF8(" 句");
        if (sectionCount > 0)
            summary << juce::String::fromUTF8(" · ") << sectionCount << juce::String::fromUTF8(" 段落");
        if (groupCount > 0)
            summary << juce::String::fromUTF8(" · ") << groupCount << juce::String::fromUTF8(" 角色标记");
        if (doc.hasAnyTimedLine())
            summary << juce::String::fromUTF8("（已含时间轴）");
    }

    previewStatsLabel.setText(summary, juce::dontSendNotification);
    const bool hasLines = !doc.lines.empty();
    importAndTapBtn.setEnabled(hasLines);
    importDirectBtn.setEnabled(hasLines);
}

void PasteLyricsOverlay::commitImport(bool goToTapSync)
{
    const auto raw = inputEditor.getText();
    if (raw.trim().isEmpty())
        return;

    auto doc = LrcParser::parseAndFormatPlainText(raw, currentOptions());
    if (doc.lines.empty())
        return;

    inputEditor.clear();
    setVisible(false);

    if (onImport)
        onImport(std::move(doc), goToTapSync && !doc.hasAnyTimedLine());
}

bool PasteLyricsOverlay::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onCancel)
            onCancel();
        return true;
    }
    return false;
}

void PasteLyricsOverlay::paint(juce::Graphics& g)
{
    // 半透明暗色遮罩
    g.fillAll(juce::Colour(0xBB060910));

    const float cardW = std::min(660.0f, static_cast<float>(getWidth()) - 48.0f);
    const float cardH = std::min(480.0f, static_cast<float>(getHeight()) - 48.0f);
    const juce::Rectangle<float> card(
        (static_cast<float>(getWidth()) - cardW) * 0.5f,
        (static_cast<float>(getHeight()) - cardH) * 0.5f,
        cardW,
        cardH);

    g.setColour(juce::Colour(0xFF131924));
    g.fillRoundedRectangle(card, 16.0f);
    g.setColour(juce::Colour(0xFF334155));
    g.drawRoundedRectangle(card, 16.0f, 1.4f);
}

void PasteLyricsOverlay::resized()
{
    const int cardW = std::min(660, getWidth() - 48);
    const int cardH = std::min(480, getHeight() - 48);
    auto card = juce::Rectangle<int>((getWidth() - cardW) / 2, (getHeight() - cardH) / 2, cardW, cardH).reduced(20, 16);

    auto headerRow = card.removeFromTop(28);
    clearBtn.setBounds(headerRow.removeFromRight(58));
    headerRow.removeFromRight(6);
    readClipboardBtn.setBounds(headerRow.removeFromRight(92));
    headerRow.removeFromRight(8);
    titleLabel.setBounds(headerRow);

    card.removeFromTop(4);
    subtitleLabel.setBounds(card.removeFromTop(20));
    card.removeFromTop(10);

    // 底部操作按钮行
    auto bottomBtns = card.removeFromBottom(34);
    cancelBtn.setBounds(bottomBtns.removeFromLeft(74));
    importAndTapBtn.setBounds(bottomBtns.removeFromRight(186));
    bottomBtns.removeFromRight(8);
    importDirectBtn.setBounds(bottomBtns.removeFromRight(164));

    card.removeFromBottom(8);

    // 选项与实时识别统计行
    auto optRow = card.removeFromBottom(26);
    splitLongLinesToggle.setBounds(optRow.removeFromLeft(210));
    optRow.removeFromLeft(6);
    extractNotesToggle.setBounds(optRow.removeFromLeft(230));
    previewStatsLabel.setBounds(optRow);

    card.removeFromBottom(10);
    inputEditor.setBounds(card);
}

} // namespace studiolyric
