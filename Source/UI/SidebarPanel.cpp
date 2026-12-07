#include "SidebarPanel.h"
#include "AppConfig.h"
#include "LookAndFeel.h"

namespace studiolyric
{

SidebarPanel::SidebarPanel(std::function<void(const AppearanceSettings&)> onAppearanceChange,
                           std::function<void(double)> onJumpToTime,
                           std::function<void(juce::Rectangle<int>)> onAboutClick)
    : onSettingsChanged(std::move(onAppearanceChange)),
      onJumpRequested(std::move(onJumpToTime)),
      onAboutRequested(std::move(onAboutClick)),
      sectionList("SectionList", this),
      scrollModeBtn(juce::String::fromUTF8("多行滚动")),
      ktvModeBtn(juce::String::fromUTF8("双行KTV")),
      wholeLineBtn(juce::String::fromUTF8("整行")),
      lineHighlightBtn(juce::String::fromUTF8("扫色")),
      wordHighlightBtn(juce::String::fromUTF8("逐字")),
      aboutSupportBtn(juce::String("v") + appinfo::kAppVersion + juce::String::fromUTF8(" · 关于 ☕")),
      langToggleBtn("EN")
{
    sectionList.setRowHeight(32);
    sectionList.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    sectionList.setOutlineThickness(0);
    addAndMakeVisible(sectionList);

    scrollModeBtn.onClick = [this] {
        settings.layoutMode = LayoutMode::Scrolling;
        updateToggleVisuals();
        if (onSettingsChanged)
            onSettingsChanged(settings);
    };
    ktvModeBtn.onClick = [this] {
        settings.layoutMode = LayoutMode::DualLineKtv;
        updateToggleVisuals();
        if (onSettingsChanged)
            onSettingsChanged(settings);
    };

    wholeLineBtn.setTooltip(juce::String::fromUTF8("整行直接全亮（无扫色，不受逐字误差干扰）"));
    wholeLineBtn.onClick = [this] {
        settings.highlightMode = HighlightMode::WholeLine;
        updateToggleVisuals();
        if (onSettingsChanged)
            onSettingsChanged(settings);
    };
    lineHighlightBtn.setTooltip(juce::String::fromUTF8("整行从左到右平滑扫色"));
    lineHighlightBtn.onClick = [this] {
        settings.highlightMode = HighlightMode::LineSweep;
        updateToggleVisuals();
        if (onSettingsChanged)
            onSettingsChanged(settings);
    };
    wordHighlightBtn.setTooltip(juce::String::fromUTF8("按逐字时间戳精确点亮（无逐字时自动降级扫色）"));
    wordHighlightBtn.onClick = [this] {
        settings.highlightMode = HighlightMode::WordByWord;
        updateToggleVisuals();
        if (onSettingsChanged)
            onSettingsChanged(settings);
    };

    aboutSupportBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF151C28));
    aboutSupportBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFF94A3B8));
    aboutSupportBtn.onClick = [this] {
        if (onAboutRequested)
            onAboutRequested(aboutSupportBtn.getScreenBounds());
    };

    langToggleBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1A2232));
    langToggleBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFF7DD3FC));
    langToggleBtn.onClick = [this] {
        settings.language = settings.isEnglish() ? AppLanguage::Chinese : AppLanguage::English;
        applyLocalizedText();
        if (onSettingsChanged)
            onSettingsChanged(settings);
    };

    addAndMakeVisible(scrollModeBtn);
    addAndMakeVisible(ktvModeBtn);
    addAndMakeVisible(wholeLineBtn);
    addAndMakeVisible(lineHighlightBtn);
    addAndMakeVisible(wordHighlightBtn);
    addAndMakeVisible(aboutSupportBtn);
    addAndMakeVisible(langToggleBtn);

    applyLocalizedText();
    updateToggleVisuals();
}

void SidebarPanel::setDocument(const LrcDocument& doc)
{
    document = doc;
    rebuildSectionsAndStats();
    sectionList.updateContent();
    repaint();
}

void SidebarPanel::setAppearance(const AppearanceSettings& newSettings)
{
    settings = newSettings;
    applyLocalizedText();
    updateToggleVisuals();
    repaint();
}

void SidebarPanel::applyLocalizedText()
{
    const bool en = settings.isEnglish();
    scrollModeBtn.setButtonText(tr(en, "多行滚动", "Scroll"));
    ktvModeBtn.setButtonText(tr(en, "双行KTV", "Dual KTV"));
    wholeLineBtn.setButtonText(tr(en, "整行", "Whole"));
    lineHighlightBtn.setButtonText(tr(en, "扫色", "Sweep"));
    wordHighlightBtn.setButtonText(tr(en, "逐字", "Word"));

    wholeLineBtn.setTooltip(tr(en, "整行直接全亮（无扫色，不受逐字误差干扰）",
                                   "Highlight the entire active line instantly without sweep jitter"));
    lineHighlightBtn.setTooltip(tr(en, "整行从左到右平滑扫色",
                                       "Smooth left-to-right karaoke fill across the active line"));
    wordHighlightBtn.setTooltip(tr(en, "按逐字时间戳精确点亮（无逐字时自动降级扫色）",
                                       "Exact word-by-word highlight (falls back to smooth sweep if untimed)"));

    aboutSupportBtn.setButtonText(juce::String("v") + appinfo::kAppVersion + tr(en, " · 关于 ☕", " · About ☕"));
    aboutSupportBtn.setTooltip(tr(en, "查看版本、关注「青岛伟豪唱片」公众号、爱发电/Ko-fi 支持与检查更新",
                                      "Version info, Support on Ko-fi / Afdian, WeChat & GitHub Releases"));

    langToggleBtn.setButtonText(en ? juce::String::fromUTF8("中文") : juce::String("EN"));
    langToggleBtn.setTooltip(tr(en, "切换界面语言为 English", "Switch UI language to 简体中文"));
}

void SidebarPanel::setActiveTime(double effectiveTimeSec)
{
    int found = -1;
    for (int i = 0; i < static_cast<int>(sections.size()); ++i)
    {
        if (effectiveTimeSec >= sections[static_cast<size_t>(i)].timeSeconds)
            found = i;
        else
            break;
    }

    if (found != activeSectionIdx)
    {
        activeSectionIdx = found;
        sectionList.repaint();
    }
}

void SidebarPanel::rebuildSectionsAndStats()
{
    sections.clear();
    for (int& c : groupCounts)
        c = 0;

    for (int i = 0; i < static_cast<int>(document.lines.size()); ++i)
    {
        const auto& l = document.lines[static_cast<size_t>(i)];
        const int gIdx = std::clamp(static_cast<int>(l.group), 0, 4);
        if (l.text.trim().isNotEmpty())
            ++groupCounts[gIdx];

        if (l.section.isNotEmpty())
        {
            sections.push_back({ l.section, l.timeSeconds, i });
        }
    }
}

void SidebarPanel::updateToggleVisuals()
{
    scrollModeBtn.setToggleState(settings.layoutMode == LayoutMode::Scrolling, juce::dontSendNotification);
    ktvModeBtn.setToggleState(settings.layoutMode == LayoutMode::DualLineKtv, juce::dontSendNotification);
    wholeLineBtn.setToggleState(settings.highlightMode == HighlightMode::WholeLine, juce::dontSendNotification);
    lineHighlightBtn.setToggleState(settings.highlightMode == HighlightMode::LineSweep, juce::dontSendNotification);
    wordHighlightBtn.setToggleState(settings.highlightMode == HighlightMode::WordByWord, juce::dontSendNotification);
}

int SidebarPanel::getNumRows()
{
    return static_cast<int>(sections.size());
}

void SidebarPanel::paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(sections.size()))
        return;

    const auto& sec = sections[static_cast<size_t>(rowNumber)];
    const bool isActive = (rowNumber == activeSectionIdx);

    auto bounds = juce::Rectangle<float>(4.0f, 2.0f, static_cast<float>(width) - 8.0f, static_cast<float>(height) - 4.0f);
    if (isActive)
    {
        g.setColour(settings.highlightColour.withAlpha(0.18f));
        g.fillRoundedRectangle(bounds, 7.0f);
        g.setColour(settings.highlightColour);
        g.fillRoundedRectangle(bounds.getX() + 2.0f, bounds.getY() + 6.0f, 3.0f, bounds.getHeight() - 12.0f, 1.5f);
    }
    else if (rowIsSelected)
    {
        g.setColour(juce::Colour(0xFF1E293B));
        g.fillRoundedRectangle(bounds, 7.0f);
    }

    g.setFont(makeStudioFont(13.0f, isActive));
    g.setColour(isActive ? juce::Colours::white : juce::Colour(0xFFCBD5E1));
    g.drawText(sec.title, bounds.reduced(12.0f, 0.0f).withTrimmedRight(46.0f), juce::Justification::centredLeft, true);

    g.setFont(makeStudioFont(11.0f, false));
    g.setColour(juce::Colour(0xFF64748B));
    const auto timeStr = (sec.timeSeconds >= 0.0) ? LrcParser::formatTimestamp(sec.timeSeconds, false) : juce::String("--:--");
    g.drawText(timeStr, bounds.reduced(8.0f, 0.0f), juce::Justification::centredRight, false);
}

void SidebarPanel::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < static_cast<int>(sections.size()) && onJumpRequested)
        onJumpRequested(sections[static_cast<size_t>(row)].timeSeconds);
}

void SidebarPanel::paint(juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xFF11151E));
    g.fillRect(full);

    // 右侧极细分割线
    g.setColour(juce::Colour(0xFF232C3C));
    g.drawVerticalLine(getWidth() - 1, 0.0f, full.getHeight());

    // 顶部歌曲信息卡片
    auto card = full.reduced(10.0f, 10.0f).removeFromTop(84.0f);
    g.setColour(juce::Colour(0xFF181F2C));
    g.fillRoundedRectangle(card, 10.0f);
    g.setColour(juce::Colour(0xFF283347));
    g.drawRoundedRectangle(card, 10.0f, 1.0f);

    const bool en = settings.isEnglish();
    const auto title = document.metadata.title.isNotEmpty()
        ? document.metadata.title
        : (document.sourceFileName.isNotEmpty() ? document.sourceFileName : tr(en, "未加载歌词", "No Lyrics Loaded"));
    const auto artist = document.metadata.artist.isNotEmpty()
        ? document.metadata.artist
        : tr(en, "拖放 .lrc / .yrc / .srt 导入", "Drop .lrc / .yrc / .srt here");

    g.setFont(makeStudioFont(14.5f, true));
    g.setColour(juce::Colours::white);
    g.drawText(title, card.reduced(10.0f, 8.0f).removeFromTop(22.0f), juce::Justification::centredLeft, true);

    g.setFont(makeStudioFont(12.0f, false));
    g.setColour(juce::Colour(0xFF94A3B8));
    g.drawText(artist, card.reduced(10.0f, 8.0f).withTrimmedTop(24.0f).removeFromTop(18.0f), juce::Justification::centredLeft, true);

    // 格式与行数徽章
    auto badgeArea = card.reduced(10.0f, 8.0f).removeFromBottom(20.0f);
    const auto fmt = document.detectedFormat.isNotEmpty() ? document.detectedFormat : tr(en, "等待导入", "Ready");
    const auto fmtW = std::min(badgeArea.getWidth() * 0.62f, measureTextWidth(makeStudioFont(11.0f, true), fmt) + 14.0f);
    const auto fmtRect = badgeArea.removeFromLeft(fmtW);

    g.setColour(settings.highlightColour.withAlpha(0.18f));
    g.fillRoundedRectangle(fmtRect, 5.0f);
    g.setColour(settings.highlightColour);
    g.setFont(makeStudioFont(11.0f, true));
    g.drawText(fmt, fmtRect, juce::Justification::centred, true);

    g.setColour(juce::Colour(0xFF64748B));
    g.setFont(makeStudioFont(11.0f, false));
    g.drawText(juce::String(document.lines.size()) + tr(en, " 句", " lines"), badgeArea, juce::Justification::centredRight, false);

    // 段落标题小标签
    g.setFont(makeStudioFont(11.5f, true));
    g.setColour(juce::Colour(0xFF64748B));
    g.drawText(tr(en, "段落大纲", "SECTIONS"), 14, 102, getWidth() - 28, 20, juce::Justification::centredLeft, false);

    if (sections.empty())
    {
        g.setFont(makeStudioFont(12.0f, false));
        g.setColour(juce::Colour(0xFF475569));
        g.drawFittedText(tr(en, "暂无段落标记\n可在编辑模式「段落」列添加",
                                "No section markers yet.\nAdd tags in Edit or Paste view."),
                         14, 130, getWidth() - 28, 44, juce::Justification::centredLeft, 3);
    }

    // 歌手分组图例（置于底部切换按钮上方）
    const int legendY = getHeight() - 156;
    g.setColour(juce::Colour(0xFF1F2838));
    g.drawHorizontalLine(legendY - 6, 12.0f, static_cast<float>(getWidth() - 12));

    const SingerGroup groups[] = { SingerGroup::Lead, SingerGroup::Chorus, SingerGroup::Male, SingerGroup::Female };
    int gx = 10;
    const int stepW = (getWidth() - 20) / 4;
    for (auto grp : groups)
    {
        const int count = groupCounts[static_cast<int>(grp)];
        const auto col = singerGroupColour(grp, settings.highlightColour);
        const float itemAlpha = (count > 0) ? 1.0f : 0.35f;

        g.setColour(col.withAlpha(itemAlpha));
        g.fillEllipse(static_cast<float>(gx), static_cast<float>(legendY) + 5.0f, 7.0f, 7.0f);

        g.setFont(makeStudioFont(10.5f, false));
        g.setColour(juce::Colour(0xFFCBD5E1).withAlpha(itemAlpha));
        g.drawText(singerGroupLabel(grp, en), gx + 9, legendY, stepW - 9, 18, juce::Justification::centredLeft, true);
        gx += stepW;
    }

    // 底部两个胶囊切换槽底框
    auto drawSlotBg = [&](juce::Rectangle<int> r) {
        g.setColour(juce::Colour(0xFF0A0D13));
        g.fillRoundedRectangle(r.toFloat(), 9.0f);
        g.setColour(juce::Colour(0xFF232C3C));
        g.drawRoundedRectangle(r.toFloat(), 9.0f, 1.0f);
    };

    const int bottomW = getWidth() - 20;
    drawSlotBg(juce::Rectangle<int>(10, getHeight() - 120, bottomW, 34));
    drawSlotBg(juce::Rectangle<int>(10, getHeight() - 78, bottomW, 34));
}

void SidebarPanel::resized()
{
    const int listTop = 124;
    const int listBottom = std::max(listTop + 20, getHeight() - 168);
    sectionList.setBounds(6, listTop, getWidth() - 12, listBottom - listTop);

    auto layoutSlot = juce::Rectangle<int>(13, getHeight() - 117, getWidth() - 26, 28);
    const int half1 = layoutSlot.getWidth() / 2;
    scrollModeBtn.setBounds(layoutSlot.removeFromLeft(half1 - 2));
    layoutSlot.removeFromLeft(4);
    ktvModeBtn.setBounds(layoutSlot);

    auto hlSlot = juce::Rectangle<int>(13, getHeight() - 75, getWidth() - 26, 28);
    const int third = (hlSlot.getWidth() - 6) / 3;
    wholeLineBtn.setBounds(hlSlot.removeFromLeft(third));
    hlSlot.removeFromLeft(3);
    lineHighlightBtn.setBounds(hlSlot.removeFromLeft(third));
    hlSlot.removeFromLeft(3);
    wordHighlightBtn.setBounds(hlSlot);

    auto bottomRow = juce::Rectangle<int>(10, getHeight() - 36, getWidth() - 20, 26);
    langToggleBtn.setBounds(bottomRow.removeFromRight(46));
    bottomRow.removeFromRight(5);
    aboutSupportBtn.setBounds(bottomRow);
}

} // namespace studiolyric
