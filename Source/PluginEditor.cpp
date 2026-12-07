#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

StudioLyricAudioProcessorEditor::StudioLyricAudioProcessorEditor(StudioLyricAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      sidebarToggleBtn(juce::String::fromUTF8("侧栏")),
      singModeBtn(juce::String::fromUTF8("演唱")),
      tapModeBtn(juce::String::fromUTF8("敲点")),
      editModeBtn(juce::String::fromUTF8("编辑")),
      pasteBtn(juce::String::fromUTF8("粘贴")),
      importBtn(juce::String::fromUTF8("导入")),
      exportBtn(juce::String::fromUTF8("导出")),
      offsetResetBtn("0"),
      boothWindowBtn(juce::String::fromUTF8("副屏")),
      remoteCastBtn(juce::String::fromUTF8("投屏")),
      mirrorQuickBtn(juce::String::fromUTF8("镜像")),
      appearanceToggleBtn(juce::String::fromUTF8("外观")),
      cleanModeBtn(juce::String::fromUTF8("纯净")),
      exitCleanModeBtn(juce::String::fromUTF8("退出纯净 (H)")),
      standalonePlayBtn(juce::String::fromUTF8("试播")),
      standaloneResetBtn(juce::String::fromUTF8("归零")),
      standaloneRecSimBtn(juce::String::fromUTF8("模拟REC")),
      sidebarPanel(
          [this](const studiolyric::AppearanceSettings& updated) { applyAppearanceUpdate(updated); },
          [this](double jumpTimeSec) {
              if (!hasHostSync)
              {
                  standaloneTimeSec = std::max(0.0, jumpTimeSec);
                  smoothedBaseTimeSec = standaloneTimeSec;
                  suppressStandaloneSeek = true;
                  standaloneSeekSlider.setValue(standaloneTimeSec, juce::dontSendNotification);
                  suppressStandaloneSeek = false;
                  showToast(studiolyric::tr(cachedAppearance.isEnglish(), "试播已跳转至 ", "Jumped to ")
                            + studiolyric::LrcParser::formatTimestamp(jumpTimeSec, false));
              }
              else
              {
                  showToast(studiolyric::tr(cachedAppearance.isEnglish(),
                                            "宿主同步模式下请在 DAW 时间轴定位至 ",
                                            "In DAW sync mode, move the DAW playhead to ")
                            + studiolyric::LrcParser::formatTimestamp(jumpTimeSec, false));
              }
          },
          [this](juce::Rectangle<int> anchorScreenBounds) {
              openAboutSupportPopup(anchorScreenBounds);
          }),
      appearancePanel([this](const studiolyric::AppearanceSettings& updated) { applyAppearanceUpdate(updated); }),
      karaokeView(false),
      tapSyncView(
          [this](studiolyric::LrcDocument tapped) {
              cachedDoc = tapped;
              audioProcessor.setLrcDocument(std::move(tapped));
              karaokeView.setDocument(cachedDoc);
              sidebarPanel.setDocument(cachedDoc);
              lyricEditorView.setDocument(cachedDoc);
              if (boothWindow != nullptr)
                  boothWindow->setDocument(cachedDoc);
              updateStandaloneSeekRange();
          },
          [this] {
              setViewMode(ViewMode::Karaoke);
              showToast(studiolyric::tr(cachedAppearance.isEnglish(),
                                        "敲点已完成，已切回演唱模式（自动同步副屏与无线投屏）",
                                        "Tap-to-Sync complete · Switched back to Sing view"));
          },
          [this] { openPasteOverlay(); },
          [this] { return smoothedBaseTimeSec; }),
      lyricEditorView(
          [this](studiolyric::LrcDocument edited) {
              cachedDoc = edited;
              audioProcessor.setLrcDocument(std::move(edited));
              karaokeView.setDocument(cachedDoc);
              sidebarPanel.setDocument(cachedDoc);
              tapSyncView.setDocument(cachedDoc);
              if (boothWindow != nullptr)
                  boothWindow->setDocument(cachedDoc);
              updateStandaloneSeekRange();
          },
          [this] { openExportDialog(); },
          [this] { return computeCurrentEffectiveTime(); }),
      pasteOverlay(
          [this](studiolyric::LrcDocument formatted, bool goToTapSync) {
              manualSingableIndex = 0;
              audioProcessor.setLrcDocument(std::move(formatted));
              syncFromProcessorIfNeeded(true);
              if (goToTapSync)
              {
                  setViewMode(ViewMode::TapSync);
                  showToast(studiolyric::tr(cachedAppearance.isEnglish(),
                                            "已自动排版整理！宿主播放后按「空格」逐句敲点即可出卡拉OK",
                                            "Auto-formatted! Press Play in DAW and tap Space to sync each line"));
              }
              else
              {
                  setViewMode(ViewMode::Karaoke);
                  if (!cachedDoc.hasAnyTimedLine())
                      showToast(studiolyric::tr(cachedAppearance.isEnglish(),
                                                "已整理导入！当前可用 ↑/↓ 键手动翻页提词，或点「敲点」打轴",
                                                "Imported! Use ↑/↓ arrows to step lines manually, or click Tap to sync"));
                  else
                      showToast(studiolyric::tr(cachedAppearance.isEnglish(), "已自动导入带时间轴歌词（", "Imported timed lyrics (")
                                + cachedDoc.detectedFormat + ")");
              }
          },
          [this] {
              pasteOverlay.setVisible(false);
              grabKeyboardFocus();
          })
{
    setLookAndFeel(&studioLookAndFeel);
    setWantsKeyboardFocus(true);

    setResizable(true, true);
    setResizeLimits(680, 420, 3840, 2160);

    sidebarToggleBtn.setTooltip(juce::String::fromUTF8("展开/收起左侧段落与模式导航栏"));
    sidebarToggleBtn.onClick = [this] { toggleSidebar(); };

    singModeBtn.onClick = [this] { setViewMode(ViewMode::Karaoke); };
    tapModeBtn.setTooltip(juce::String::fromUTF8("原创歌曲极速敲点打轴：宿主播放时按空格逐句生成卡拉OK"));
    tapModeBtn.onClick = [this] { setViewMode(ViewMode::TapSync); };
    editModeBtn.onClick = [this] { setViewMode(ViewMode::Edit); };

    pasteBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E3A5F));
    pasteBtn.setTooltip(juce::String::fromUTF8("直接粘贴微信/文档纯文本歌词，自动清洗排版（Cmd+V）"));
    pasteBtn.onClick = [this] { openPasteOverlay(); };

    importBtn.setTooltip(juce::String::fromUTF8("导入 .lrc / .yrc / .srt 歌词文件"));
    importBtn.onClick = [this] { openImportDialog(); };
    exportBtn.setTooltip(juce::String::fromUTF8("导出保存为 .lrc 或 .srt 文件"));
    exportBtn.onClick = [this] { openExportDialog(); };

    offsetLabel.setText(juce::String::fromUTF8("提前:"), juce::dontSendNotification);
    offsetLabel.setFont(studiolyric::makeStudioFont(12.0f, false));
    offsetLabel.setJustificationType(juce::Justification::centredRight);

    offsetSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    offsetSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 24);
    offsetSlider.setTextValueSuffix("ms");
    offsetSlider.setDoubleClickReturnValue(true, 0.0);
    offsetSlider.setTooltip(juce::String::fromUTF8("正值让歌词提前出现（留出吸气气口），负值延后"));
    offsetAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.getAPVTS(), StudioLyricAudioProcessor::kOffsetParamId, offsetSlider);

    offsetResetBtn.setTooltip(juce::String::fromUTF8("提前量归零"));
    offsetResetBtn.onClick = [this] {
        if (auto* param = audioProcessor.getAPVTS().getParameter(StudioLyricAudioProcessor::kOffsetParamId))
            param->setValueNotifyingHost(param->getDefaultValue());
    };

    boothWindowBtn.setTooltip(juce::String::fromUTF8("弹出独立录音间纯歌词副屏（可拖至第二显示器全屏）"));
    boothWindowBtn.onClick = [this] { toggleBoothWindow(); };

    remoteCastBtn.setTooltip(juce::String::fromUTF8("开启局域网扫码无线投屏（iPad / 手机浏览器免装 App 60fps 同步看词）"));
    remoteCastBtn.onClick = [this] { openRemoteCastPopup(); };

    mirrorQuickBtn.setTooltip(juce::String::fromUTF8("水平镜像翻转（适配物理分光玻璃提词器）"));
    mirrorQuickBtn.onClick = [this] { toggleMirrorQuick(); };

    appearanceToggleBtn.setTooltip(juce::String::fromUTF8("展开/折叠主题配色、背景图与字号设置"));
    appearanceToggleBtn.onClick = [this] { toggleAppearancePanel(); };

    cleanModeBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF263448));
    cleanModeBtn.setTooltip(juce::String::fromUTF8("隐藏全部工具栏进入纯净提词模式（快捷键 H）"));
    cleanModeBtn.onClick = [this] { setCleanMode(true); };

    addAndMakeVisible(sidebarToggleBtn);
    addAndMakeVisible(singModeBtn);
    addAndMakeVisible(tapModeBtn);
    addAndMakeVisible(editModeBtn);
    addAndMakeVisible(pasteBtn);
    addAndMakeVisible(importBtn);
    addAndMakeVisible(exportBtn);
    addAndMakeVisible(offsetLabel);
    addAndMakeVisible(offsetSlider);
    addAndMakeVisible(offsetResetBtn);
    addAndMakeVisible(boothWindowBtn);
    addAndMakeVisible(remoteCastBtn);
    addAndMakeVisible(mirrorQuickBtn);
    addAndMakeVisible(appearanceToggleBtn);
    addAndMakeVisible(cleanModeBtn);

    addAndMakeVisible(sidebarPanel);
    addChildComponent(appearancePanel);
    addAndMakeVisible(karaokeView);
    addChildComponent(tapSyncView);
    addChildComponent(lyricEditorView);
    addChildComponent(pasteOverlay);

    exitCleanModeBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xBB1E293B));
    exitCleanModeBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xDDFFFFFF));
    exitCleanModeBtn.setAlpha(0.24f);
    exitCleanModeBtn.onClick = [this] { setCleanMode(false); };
    addChildComponent(exitCleanModeBtn);

    // Standalone 独立试播控制条
    standalonePlayBtn.onClick = [this] {
        standalonePlaying = !standalonePlaying;
        const bool en = cachedAppearance.isEnglish();
        standalonePlayBtn.setButtonText(standalonePlaying
                                            ? studiolyric::tr(en, "暂停", "Pause")
                                            : studiolyric::tr(en, "试播", "Play"));
    };
    standaloneResetBtn.onClick = [this] {
        standaloneTimeSec = 0.0;
        smoothedBaseTimeSec = 0.0;
        suppressStandaloneSeek = true;
        standaloneSeekSlider.setValue(0.0, juce::dontSendNotification);
        suppressStandaloneSeek = false;
    };
    standaloneRecSimBtn.setClickingTogglesState(true);
    standaloneRecSimBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFDC2626));
    standaloneRecSimBtn.setTooltip(juce::String::fromUTF8("在独立试播下预览宿主 REC 录音红灯效果"));
    standaloneRecSimBtn.onClick = [this] {
        standaloneSimRec = standaloneRecSimBtn.getToggleState();
    };

    standaloneSeekSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    standaloneSeekSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    standaloneSeekSlider.setRange(0.0, 120.0, 0.05);
    standaloneSeekSlider.onValueChange = [this] {
        if (suppressStandaloneSeek)
            return;
        standaloneTimeSec = standaloneSeekSlider.getValue();
        smoothedBaseTimeSec = standaloneTimeSec;
    };

    standaloneInfoLabel.setText(juce::String::fromUTF8("Standalone 试播"), juce::dontSendNotification);
    standaloneInfoLabel.setFont(studiolyric::makeStudioFont(11.5f, false));
    standaloneInfoLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
    standaloneInfoLabel.setJustificationType(juce::Justification::centredRight);

    addChildComponent(standalonePlayBtn);
    addChildComponent(standaloneResetBtn);
    addChildComponent(standaloneRecSimBtn);
    addChildComponent(standaloneSeekSlider);
    addChildComponent(standaloneInfoLabel);

    syncFromProcessorIfNeeded(true);
    setViewMode(ViewMode::Karaoke);

    setSize(audioProcessor.getSavedEditorWidth(), audioProcessor.getSavedEditorHeight());

    lastTimerMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz(60);
}

StudioLyricAudioProcessorEditor::~StudioLyricAudioProcessorEditor()
{
    stopTimer();
    boothWindow.reset();
    setLookAndFeel(nullptr);
}

void StudioLyricAudioProcessorEditor::applyAppearanceUpdate(const studiolyric::AppearanceSettings& updated)
{
    cachedAppearance = updated;
    audioProcessor.setAppearanceSettings(updated);
    karaokeView.setAppearance(updated);
    sidebarPanel.setAppearance(updated);
    appearancePanel.setSettings(updated);
    mirrorQuickBtn.setToggleState(updated.mirrorHorizontal, juce::dontSendNotification);
    sidebarToggleBtn.setToggleState(updated.showSidebar, juce::dontSendNotification);

    if (boothWindow != nullptr)
        boothWindow->setAppearance(updated);

    applyLocalizedText();
    resized();
}

void StudioLyricAudioProcessorEditor::applyLocalizedText()
{
    const bool en = cachedAppearance.isEnglish();
    tapSyncView.setEnglish(en);
    lyricEditorView.setEnglish(en);
    pasteOverlay.setEnglish(en);

    sidebarToggleBtn.setButtonText(studiolyric::tr(en, "侧栏", "Side"));
    sidebarToggleBtn.setTooltip(studiolyric::tr(en, "展开/收起左侧段落与模式导航栏", "Toggle left sections & mode sidebar"));

    singModeBtn.setButtonText(studiolyric::tr(en, "演唱", "Sing"));
    tapModeBtn.setButtonText(studiolyric::tr(en, "敲点", "Tap"));
    tapModeBtn.setTooltip(studiolyric::tr(en, "原创歌曲极速敲点打轴：宿主播放时按空格逐句生成卡拉OK",
                                              "Tap-to-Sync workbench: press Space on beat to time original songs"));
    editModeBtn.setButtonText(studiolyric::tr(en, "编辑", "Edit"));

    pasteBtn.setButtonText(studiolyric::tr(en, "粘贴", "Paste"));
    pasteBtn.setTooltip(studiolyric::tr(en, "直接粘贴微信/文档纯文本歌词，自动清洗排版（Cmd+V）",
                                            "Smart-paste plain text lyrics and auto-format (Cmd+V)"));
    importBtn.setButtonText(studiolyric::tr(en, "导入", "Open"));
    importBtn.setTooltip(studiolyric::tr(en, "导入 .lrc / .yrc / .srt 歌词文件", "Import .lrc / .yrc / .srt / .txt lyrics"));
    exportBtn.setButtonText(studiolyric::tr(en, "导出", "Save"));
    exportBtn.setTooltip(studiolyric::tr(en, "导出保存为 .lrc 或 .srt 文件", "Export lyrics to .lrc or .srt"));

    offsetLabel.setText(studiolyric::tr(en, "提前:", "Lead:"), juce::dontSendNotification);
    offsetSlider.setTooltip(studiolyric::tr(en, "正值让歌词提前出现（留出吸气气口），负值延后",
                                                "Positive values show lyrics earlier (breath lead), negative values delay"));
    offsetResetBtn.setTooltip(studiolyric::tr(en, "提前量归零", "Reset lead offset to 0 ms"));

    boothWindowBtn.setButtonText(studiolyric::tr(en, "副屏", "Booth"));
    boothWindowBtn.setTooltip(studiolyric::tr(en, "弹出独立录音间纯歌词副屏（可拖至第二显示器全屏）",
                                                  "Pop out a clean secondary monitor window for the vocal booth"));
    remoteCastBtn.setTooltip(studiolyric::tr(en, "开启局域网扫码无线投屏（iPad / 手机浏览器免装 App 60fps 同步看词）",
                                                 "Wireless QR code LAN casting to vocalist iPad / phone browser"));
    mirrorQuickBtn.setButtonText(studiolyric::tr(en, "镜像", "Flip"));
    mirrorQuickBtn.setTooltip(studiolyric::tr(en, "水平镜像翻转（适配物理分光玻璃提词器）",
                                                  "Horizontal mirror flip for beam-splitter glass teleprompters (M)"));
    appearanceToggleBtn.setButtonText(studiolyric::tr(en, "外观", "Style"));
    appearanceToggleBtn.setTooltip(studiolyric::tr(en, "展开/折叠主题配色、背景图与字号设置",
                                                       "Toggle theme, background, font size & language settings"));
    cleanModeBtn.setButtonText(studiolyric::tr(en, "纯净", "Clean"));
    cleanModeBtn.setTooltip(studiolyric::tr(en, "隐藏全部工具栏进入纯净提词模式（快捷键 H）",
                                                "Hide all toolbars for distraction-free Clean Mode (H)"));
    exitCleanModeBtn.setButtonText(studiolyric::tr(en, "退出纯净 (H)", "Exit Clean (H)"));

    standalonePlayBtn.setButtonText(standalonePlaying
                                        ? studiolyric::tr(en, "暂停", "Pause")
                                        : studiolyric::tr(en, "试播", "Play"));
    standaloneResetBtn.setButtonText(studiolyric::tr(en, "归零", "Zero"));
    standaloneRecSimBtn.setButtonText(studiolyric::tr(en, "模拟REC", "Sim REC"));
    standaloneRecSimBtn.setTooltip(studiolyric::tr(en, "在独立试播下预览宿主 REC 录音红灯效果",
                                                       "Preview DAW REC ON AIR tally light in Standalone mode"));
    standaloneInfoLabel.setText(studiolyric::tr(en, "Standalone 试播", "Standalone"), juce::dontSendNotification);

    updateRemoteCastButtonVisual();
}

void StudioLyricAudioProcessorEditor::syncFromProcessorIfNeeded(bool force)
{
    const auto rev = audioProcessor.getDataRevision();
    if (!force && rev == lastKnownRevision)
        return;

    lastKnownRevision = rev;
    cachedDoc = audioProcessor.getLrcDocumentCopy();
    cachedAppearance = audioProcessor.getAppearanceSettings();

    karaokeView.setDocument(cachedDoc);
    karaokeView.setAppearance(cachedAppearance);
    sidebarPanel.setDocument(cachedDoc);
    sidebarPanel.setAppearance(cachedAppearance);
    tapSyncView.setDocument(cachedDoc);
    lyricEditorView.setDocument(cachedDoc);
    appearancePanel.setSettings(cachedAppearance);
    if (boothWindow != nullptr)
    {
        boothWindow->setDocument(cachedDoc);
        boothWindow->setAppearance(cachedAppearance);
    }

    mirrorQuickBtn.setToggleState(cachedAppearance.mirrorHorizontal, juce::dontSendNotification);
    sidebarToggleBtn.setToggleState(cachedAppearance.showSidebar, juce::dontSendNotification);
    applyLocalizedText();
    updateStandaloneSeekRange();

    setCleanMode(cachedAppearance.cleanMode);
}

void StudioLyricAudioProcessorEditor::updateStandaloneSeekRange()
{
    double maxSec = 60.0;
    if (!cachedDoc.lines.empty())
        maxSec = std::max(30.0, cachedDoc.lines.back().timeSeconds + 10.0);

    suppressStandaloneSeek = true;
    standaloneSeekSlider.setRange(0.0, maxSec, 0.05);
    standaloneSeekSlider.setValue(std::clamp(standaloneTimeSec, 0.0, maxSec), juce::dontSendNotification);
    suppressStandaloneSeek = false;
}

void StudioLyricAudioProcessorEditor::setViewMode(ViewMode mode)
{
    currentMode = mode;

    const bool isKaraoke = (currentMode == ViewMode::Karaoke);
    const bool isTap = (currentMode == ViewMode::TapSync);
    const bool isEdit = (currentMode == ViewMode::Edit);

    singModeBtn.setToggleState(isKaraoke, juce::dontSendNotification);
    tapModeBtn.setToggleState(isTap, juce::dontSendNotification);
    editModeBtn.setToggleState(isEdit, juce::dontSendNotification);

    karaokeView.setVisible(isKaraoke);
    tapSyncView.setVisible(isTap);
    lyricEditorView.setVisible(isEdit);

    if (!isKaraoke && cachedAppearance.cleanMode)
        setCleanMode(false);

    resized();

    if (isTap)
        tapSyncView.grabKeyboardFocus();
}

void StudioLyricAudioProcessorEditor::setCleanMode(bool enable)
{
    if (enable && currentMode != ViewMode::Karaoke)
        setViewMode(ViewMode::Karaoke);

    if (cachedAppearance.cleanMode != enable)
    {
        cachedAppearance.cleanMode = enable;
        audioProcessor.setAppearanceSettings(cachedAppearance);
    }

    karaokeView.setAppearance(cachedAppearance);

    const bool showChrome = !enable;
    sidebarToggleBtn.setVisible(showChrome);
    singModeBtn.setVisible(showChrome);
    tapModeBtn.setVisible(showChrome);
    editModeBtn.setVisible(showChrome);
    pasteBtn.setVisible(showChrome);
    importBtn.setVisible(showChrome);
    exportBtn.setVisible(showChrome);
    offsetLabel.setVisible(showChrome);
    offsetSlider.setVisible(showChrome);
    offsetResetBtn.setVisible(showChrome);
    boothWindowBtn.setVisible(showChrome);
    remoteCastBtn.setVisible(showChrome);
    mirrorQuickBtn.setVisible(showChrome);
    appearanceToggleBtn.setVisible(showChrome);
    cleanModeBtn.setVisible(showChrome);
    appearancePanel.setVisible(showChrome && showAppearancePanel);

    exitCleanModeBtn.setVisible(enable);
    if (enable)
        exitCleanModeBtn.toFront(false);

    resized();
}

void StudioLyricAudioProcessorEditor::toggleSidebar()
{
    auto next = cachedAppearance;
    next.showSidebar = !next.showSidebar;
    applyAppearanceUpdate(next);
}

void StudioLyricAudioProcessorEditor::toggleMirrorQuick()
{
    auto next = cachedAppearance;
    next.mirrorHorizontal = !next.mirrorHorizontal;
    applyAppearanceUpdate(next);
}

void StudioLyricAudioProcessorEditor::toggleAppearancePanel()
{
    showAppearancePanel = !showAppearancePanel;
    appearanceToggleBtn.setToggleState(showAppearancePanel, juce::dontSendNotification);
    appearancePanel.setVisible(!cachedAppearance.cleanMode && showAppearancePanel);
    resized();
}

void StudioLyricAudioProcessorEditor::toggleBoothWindow()
{
    if (boothWindow != nullptr)
    {
        boothWindow.reset();
        boothWindowBtn.setToggleState(false, juce::dontSendNotification);
        showToast(juce::String::fromUTF8("已关闭录音间副屏窗口"));
        return;
    }

    boothWindow = std::make_unique<studiolyric::BoothWindow>([this] {
        juce::MessageManager::callAsync([safeThis = juce::Component::SafePointer<StudioLyricAudioProcessorEditor>(this)] {
            if (safeThis != nullptr)
            {
                safeThis->boothWindow.reset();
                safeThis->boothWindowBtn.setToggleState(false, juce::dontSendNotification);
            }
        });
    });

    boothWindow->setLookAndFeel(&studioLookAndFeel);
    boothWindow->setDocument(cachedDoc);
    boothWindow->setAppearance(cachedAppearance);
    boothWindowBtn.setToggleState(true, juce::dontSendNotification);
    showToast(studiolyric::tr(cachedAppearance.isEnglish(),
                              "已弹出录音间纯歌词副屏（可拖到第二显示器双击全屏）",
                              "Vocal Booth window opened (drag to 2nd monitor & double-click for fullscreen)"));
}

void StudioLyricAudioProcessorEditor::openPasteOverlay()
{
    if (cachedAppearance.cleanMode)
        setCleanMode(false);
    pasteOverlay.setBounds(getLocalBounds());
    pasteOverlay.openAndLoadClipboard();
}

void StudioLyricAudioProcessorEditor::stepManualLine(int delta)
{
    if (cachedDoc.lines.empty() || cachedDoc.hasAnyTimedLine())
        return;

    int singableCount = 0;
    for (const auto& l : cachedDoc.lines)
        if (l.text.trim().isNotEmpty())
            ++singableCount;

    if (singableCount <= 0)
        return;

    manualSingableIndex = std::clamp(manualSingableIndex + delta, 0, singableCount - 1);
}

void StudioLyricAudioProcessorEditor::openRemoteCastPopup()
{
    auto popup = std::make_unique<studiolyric::RemoteCastPopup>(
        audioProcessor.getRemoteSyncServer(),
        cachedAppearance.isEnglish(),
        [safeThis = juce::Component::SafePointer<StudioLyricAudioProcessorEditor>(this)] {
            if (safeThis != nullptr)
                safeThis->updateRemoteCastButtonVisual();
        });
    juce::CallOutBox::launchAsynchronously(std::move(popup), remoteCastBtn.getScreenBounds(), nullptr);
    updateRemoteCastButtonVisual();
}

void StudioLyricAudioProcessorEditor::openAboutSupportPopup(juce::Rectangle<int> anchorScreenBounds)
{
    auto popup = std::make_unique<studiolyric::AboutSupportPopup>(cachedAppearance.isEnglish());
    juce::CallOutBox::launchAsynchronously(std::move(popup), anchorScreenBounds, nullptr);
}

void StudioLyricAudioProcessorEditor::updateRemoteCastButtonVisual()
{
    auto& server = audioProcessor.getRemoteSyncServer();
    const bool isOn = server.isRunning();
    const bool en = cachedAppearance.isEnglish();
    remoteCastBtn.setToggleState(isOn, juce::dontSendNotification);

    const auto base = studiolyric::tr(en, "投屏", "Cast");
    if (isOn)
    {
        const int clients = server.getConnectedClientCount();
        remoteCastBtn.setButtonText(clients > 0
                                        ? (base + "(" + juce::String(clients) + ")")
                                        : (base + juce::String::fromUTF8("●")));
    }
    else
    {
        remoteCastBtn.setButtonText(base);
    }
}

void StudioLyricAudioProcessorEditor::openImportDialog()
{
    const bool en = cachedAppearance.isEnglish();
    activeFileChooser = std::make_unique<juce::FileChooser>(
        studiolyric::tr(en, "选择歌词文件（支持 LRC / 逐字 LRC / YRC / SRT）",
                            "Open Lyrics File (.lrc / .yrc / .srt / .txt)"),
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory),
        "*.lrc;*.yrc;*.srt;*.txt");

    constexpr auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    activeFileChooser->launchAsync(flags, [this](const juce::FileChooser& chooser) {
        const auto file = chooser.getResult();
        if (!file.existsAsFile())
            return;

        juce::String err;
        if (audioProcessor.loadLrcFromFile(file, err))
        {
            syncFromProcessorIfNeeded(true);
            showToast(studiolyric::tr(cachedAppearance.isEnglish(), "已导入：", "Loaded: ")
                      + file.getFileName() + "  (" + cachedDoc.detectedFormat + ")");
        }
        else
        {
            showToast(err, true);
        }
    });
}

void StudioLyricAudioProcessorEditor::openExportDialog()
{
    const auto defaultName = cachedDoc.sourceFileName.isNotEmpty()
        ? cachedDoc.sourceFileName
        : juce::String("lyrics_edited.lrc");

    const auto defaultFile = juce::File::getSpecialLocation(juce::File::userDesktopDirectory).getChildFile(defaultName);

    activeFileChooser = std::make_unique<juce::FileChooser>(
        studiolyric::tr(cachedAppearance.isEnglish(), "导出保存为 .lrc 或 .srt 文件", "Export Lyrics (.lrc or .srt)"),
        defaultFile,
        "*.lrc;*.srt");

    constexpr auto flags = juce::FileBrowserComponent::saveMode
                         | juce::FileBrowserComponent::canSelectFiles
                         | juce::FileBrowserComponent::warnAboutOverwriting;

    activeFileChooser->launchAsync(flags, [this](const juce::FileChooser& chooser) {
        auto file = chooser.getResult();
        if (file == juce::File())
            return;

        if (!file.hasFileExtension(".lrc") && !file.hasFileExtension(".srt"))
            file = file.withFileExtension(".lrc");

        juce::String err;
        if (audioProcessor.saveLrcToFile(file, err))
            showToast(studiolyric::tr(cachedAppearance.isEnglish(), "已导出保存至：", "Saved to: ") + file.getFileName());
        else
            showToast(err, true);
    });
}

void StudioLyricAudioProcessorEditor::showToast(const juce::String& message, bool isError)
{
    toastMessage = message;
    toastIsError = isError;
    toastExpireMs = juce::Time::getMillisecondCounterHiRes() + 3200.0;
    repaint();
}

double StudioLyricAudioProcessorEditor::computeCurrentEffectiveTime() const noexcept
{
    const double offsetSec = static_cast<double>(audioProcessor.getOffsetMs()) / 1000.0;
    return std::max(0.0, smoothedBaseTimeSec + offsetSec);
}

void StudioLyricAudioProcessorEditor::timerCallback()
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    const double dtSec = std::clamp((nowMs - lastTimerMs) / 1000.0, 0.001, 0.1);
    lastTimerMs = nowMs;

    syncFromProcessorIfNeeded(false);

    const auto transport = audioProcessor.getTransportSnapshot();
    const bool prevHasHost = hasHostSync;
    hasHostSync = transport.hasHostPosition;
    if (prevHasHost != hasHostSync)
        resized();

    bool isPlayingNow = false;
    bool isRecordingNow = false;

    if (hasHostSync)
    {
        isPlayingNow = transport.isPlaying;
        isRecordingNow = transport.isRecording;

        if (transport.updateCounter != lastHostCounter)
        {
            lastHostCounter = transport.updateCounter;
            if (!isPlayingNow || std::abs(transport.timeSeconds - smoothedBaseTimeSec) > 0.045)
                smoothedBaseTimeSec = transport.timeSeconds;
            else
                smoothedBaseTimeSec += (transport.timeSeconds - smoothedBaseTimeSec) * 0.35;
        }
        else if (isPlayingNow)
        {
            smoothedBaseTimeSec += dtSec;
        }
    }
    else
    {
        isPlayingNow = standalonePlaying;
        isRecordingNow = standaloneSimRec;
        if (standalonePlaying)
        {
            standaloneTimeSec += dtSec;
            const double maxRange = standaloneSeekSlider.getMaximum();
            if (standaloneTimeSec >= maxRange)
            {
                standaloneTimeSec = maxRange;
                standalonePlaying = false;
                standalonePlayBtn.setButtonText(studiolyric::tr(cachedAppearance.isEnglish(), "试播", "Play"));
            }
            suppressStandaloneSeek = true;
            standaloneSeekSlider.setValue(standaloneTimeSec, juce::dontSendNotification);
            suppressStandaloneSeek = false;
        }
        smoothedBaseTimeSec = standaloneTimeSec;
    }

    const float offsetMs = audioProcessor.getOffsetMs();
    const double effectiveTimeSec = std::max(0.0, smoothedBaseTimeSec + static_cast<double>(offsetMs) / 1000.0);

    studiolyric::KaraokeRenderContext ctx;
    ctx.effectiveTimeSec = effectiveTimeSec;
    ctx.dtSeconds = dtSec;
    ctx.isPlaying = isPlayingNow;
    ctx.isRecording = isRecordingNow;
    ctx.hasHostSync = hasHostSync;
    ctx.hasBeatInfo = hasHostSync && transport.hasBeatInfo;
    ctx.bpm = transport.bpm;
    ctx.ppqPosition = transport.ppqPosition;
    ctx.ppqBarStart = transport.ppqBarStart;
    ctx.barNumber = transport.barNumber;
    ctx.timeSigNum = transport.timeSigNumerator;
    ctx.timeSigDen = transport.timeSigDenominator;
    ctx.offsetMs = offsetMs;
    ctx.manualSingableIndex = (!cachedDoc.hasAnyTimedLine() && !cachedDoc.lines.empty()) ? manualSingableIndex : -1;
    ctx.isEnglish = cachedAppearance.isEnglish();

    karaokeView.updatePlayback(ctx);
    sidebarPanel.setActiveTime(effectiveTimeSec);

    if (currentMode == ViewMode::TapSync)
        tapSyncView.updateLiveClock(smoothedBaseTimeSec, isPlayingNow, hasHostSync);

    if (boothWindow != nullptr)
        boothWindow->updatePlayback(ctx);

    if (audioProcessor.getRemoteSyncServer().isRunning())
    {
        audioProcessor.getRemoteSyncServer().updateLiveState(ctx);
        updateRemoteCastButtonVisual();
    }

    if (currentMode == ViewMode::Edit)
    {
        const auto eval = studiolyric::LrcParser::evaluatePlayback(cachedDoc.lines, effectiveTimeSec);
        lyricEditorView.setActivePlayRow(eval.currentIndex);
    }

    if (cachedAppearance.cleanMode && exitCleanModeBtn.isVisible())
    {
        const bool hovered = exitCleanModeBtn.isMouseOver(true);
        const float targetAlpha = hovered ? 0.92f : 0.22f;
        if (std::abs(exitCleanModeBtn.getAlpha() - targetAlpha) > 0.01f)
            exitCleanModeBtn.setAlpha(targetAlpha);
    }

    if (toastMessage.isNotEmpty() && nowMs > toastExpireMs)
    {
        toastMessage.clear();
        repaint();
    }
}

void StudioLyricAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF0A0D14));

    if (!cachedAppearance.cleanMode)
    {
        g.setColour(juce::Colour(0xFF141924));
        g.fillRect(0, 0, getWidth(), 46);
        g.setColour(juce::Colour(0xFF232C3C));
        g.drawHorizontalLine(45, 0.0f, static_cast<float>(getWidth()));

        if (!hasHostSync)
        {
            const int barY = getHeight() - 38;
            g.setColour(juce::Colour(0xFF131822));
            g.fillRect(0, barY, getWidth(), 38);
            g.setColour(juce::Colour(0xFF232C3C));
            g.drawHorizontalLine(barY, 0.0f, static_cast<float>(getWidth()));
        }
    }
}

void StudioLyricAudioProcessorEditor::paintOverChildren(juce::Graphics& g)
{
    if (isDraggingFile)
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xCC090D16));
        g.fillRect(bounds);

        const auto box = bounds.reduced(24.0f);
        g.setColour(juce::Colour(0xFF38BDF8));
        g.drawRoundedRectangle(box, 16.0f, 3.0f);

        g.setFont(studiolyric::makeStudioFont(25.0f, true));
        g.drawText(studiolyric::tr(cachedAppearance.isEnglish(),
                                   "松开鼠标导入 .lrc / .yrc / .srt 歌词文件",
                                   "Drop to Import .lrc / .yrc / .srt / .txt Lyrics"),
                   box, juce::Justification::centred, false);
    }

    if (toastMessage.isNotEmpty())
    {
        const auto font = studiolyric::makeStudioFont(13.0f, false);
        const float textW = studiolyric::measureTextWidth(font, toastMessage);
        const float pillW = std::clamp(textW + 34.0f, 180.0f, static_cast<float>(getWidth()) - 40.0f);
        const float pillH = 32.0f;
        const float pillY = static_cast<float>(getHeight()) - (hasHostSync || cachedAppearance.cleanMode ? 52.0f : 84.0f);

        const juce::Rectangle<float> pill((static_cast<float>(getWidth()) - pillW) * 0.5f, pillY, pillW, pillH);
        g.setColour(toastIsError ? juce::Colour(0xEE7F1D1D) : juce::Colour(0xEE182130));
        g.fillRoundedRectangle(pill, 16.0f);
        g.setColour(toastIsError ? juce::Colour(0xFFF87171) : juce::Colour(0xFF38BDF8));
        g.drawRoundedRectangle(pill, 16.0f, 1.2f);

        g.setFont(font);
        g.setColour(juce::Colours::white);
        g.drawText(toastMessage, pill, juce::Justification::centred, true);
    }
}

void StudioLyricAudioProcessorEditor::resized()
{
    audioProcessor.setSavedEditorSize(getWidth(), getHeight());

    auto area = getLocalBounds();
    const bool clean = cachedAppearance.cleanMode;

    if (!clean)
    {
        auto topBar = area.removeFromTop(46).reduced(10, 9);

        // 左侧：侧栏 + 模式切换（演唱/敲点/编辑）+ 粘贴/导入/导出
        sidebarToggleBtn.setBounds(topBar.removeFromLeft(44));
        topBar.removeFromLeft(5);
        singModeBtn.setBounds(topBar.removeFromLeft(46));
        topBar.removeFromLeft(2);
        tapModeBtn.setBounds(topBar.removeFromLeft(46));
        topBar.removeFromLeft(2);
        editModeBtn.setBounds(topBar.removeFromLeft(46));
        topBar.removeFromLeft(8);
        pasteBtn.setBounds(topBar.removeFromLeft(46));
        topBar.removeFromLeft(3);
        importBtn.setBounds(topBar.removeFromLeft(46));
        topBar.removeFromLeft(3);
        exportBtn.setBounds(topBar.removeFromLeft(46));

        // 右侧：副屏 + 投屏 + 镜像 + 外观 + 纯净
        cleanModeBtn.setBounds(topBar.removeFromRight(46));
        topBar.removeFromRight(3);
        appearanceToggleBtn.setBounds(topBar.removeFromRight(46));
        topBar.removeFromRight(3);
        mirrorQuickBtn.setBounds(topBar.removeFromRight(46));
        topBar.removeFromRight(3);
        remoteCastBtn.setBounds(topBar.removeFromRight(58));
        topBar.removeFromRight(3);
        boothWindowBtn.setBounds(topBar.removeFromRight(46));
        topBar.removeFromRight(6);

        // 中间：提前量微调 (-2000 ~ +2000 ms)
        if (topBar.getWidth() >= 156)
        {
            offsetLabel.setVisible(true);
            offsetSlider.setVisible(true);
            offsetResetBtn.setVisible(true);

            offsetResetBtn.setBounds(topBar.removeFromRight(24));
            topBar.removeFromRight(4);
            offsetLabel.setBounds(topBar.removeFromLeft(40));
            offsetSlider.setBounds(topBar);
        }
        else
        {
            offsetLabel.setVisible(false);
            offsetSlider.setVisible(false);
            offsetResetBtn.setVisible(false);
        }

        // 可折叠外观自定义抽屉面板
        if (showAppearancePanel)
            appearancePanel.setBounds(area.removeFromTop(108));

        // Standalone 试播控制条
        const bool showStandaloneBar = !hasHostSync;
        standalonePlayBtn.setVisible(showStandaloneBar);
        standaloneResetBtn.setVisible(showStandaloneBar);
        standaloneRecSimBtn.setVisible(showStandaloneBar);
        standaloneSeekSlider.setVisible(showStandaloneBar);
        standaloneInfoLabel.setVisible(showStandaloneBar);

        if (showStandaloneBar)
        {
            auto bottomBar = area.removeFromBottom(38).reduced(10, 6);
            standalonePlayBtn.setBounds(bottomBar.removeFromLeft(58));
            bottomBar.removeFromLeft(5);
            standaloneResetBtn.setBounds(bottomBar.removeFromLeft(50));
            bottomBar.removeFromLeft(5);
            standaloneRecSimBtn.setBounds(bottomBar.removeFromLeft(74));
            bottomBar.removeFromLeft(8);
            standaloneInfoLabel.setBounds(bottomBar.removeFromRight(98));
            bottomBar.removeFromRight(6);
            standaloneSeekSlider.setBounds(bottomBar);
        }

        // 左侧可折叠导航栏（仅在演唱模式且窗口足够宽时显示）
        const bool showSide = (currentMode == ViewMode::Karaoke) && cachedAppearance.showSidebar && (getWidth() >= 760);
        sidebarPanel.setVisible(showSide);
        if (showSide)
            sidebarPanel.setBounds(area.removeFromLeft(208));
    }
    else
    {
        sidebarPanel.setVisible(false);
        standalonePlayBtn.setVisible(false);
        standaloneResetBtn.setVisible(false);
        standaloneRecSimBtn.setVisible(false);
        standaloneSeekSlider.setVisible(false);
        standaloneInfoLabel.setVisible(false);
        exitCleanModeBtn.setBounds(getWidth() - 118, 12, 106, 28);
    }

    karaokeView.setBounds(area);
    tapSyncView.setBounds(area);
    lyricEditorView.setBounds(area);
    pasteOverlay.setBounds(getLocalBounds());
}

void StudioLyricAudioProcessorEditor::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (currentMode == ViewMode::Karaoke && !pasteOverlay.isVisible() && !cachedDoc.hasAnyTimedLine() && !cachedDoc.lines.empty())
    {
        if (wheel.deltaY < -0.05f)
            stepManualLine(+1);
        else if (wheel.deltaY > 0.05f)
            stepManualLine(-1);
        return;
    }
    juce::AudioProcessorEditor::mouseWheelMove(event, wheel);
}

bool StudioLyricAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress('v', juce::ModifierKeys::commandModifier, 0)
        && currentMode != ViewMode::Edit
        && !pasteOverlay.isVisible())
    {
        openPasteOverlay();
        return true;
    }

    if (currentMode == ViewMode::Karaoke && !cachedDoc.hasAnyTimedLine() && !cachedDoc.lines.empty())
    {
        if (key == juce::KeyPress::downKey || key == juce::KeyPress::rightKey || key == juce::KeyPress::pageDownKey)
        {
            stepManualLine(+1);
            return true;
        }
        if (key == juce::KeyPress::upKey || key == juce::KeyPress::leftKey || key == juce::KeyPress::pageUpKey)
        {
            stepManualLine(-1);
            return true;
        }
    }

    if (key == juce::KeyPress::escapeKey && cachedAppearance.cleanMode)
    {
        setCleanMode(false);
        return true;
    }

    if ((key.getTextCharacter() == 'h' || key.getTextCharacter() == 'H')
        && currentMode == ViewMode::Karaoke)
    {
        setCleanMode(!cachedAppearance.cleanMode);
        return true;
    }

    if ((key.getTextCharacter() == 'm' || key.getTextCharacter() == 'M')
        && currentMode == ViewMode::Karaoke)
    {
        toggleMirrorQuick();
        return true;
    }

    if (key == juce::KeyPress::spaceKey && !hasHostSync && currentMode == ViewMode::Karaoke)
    {
        standalonePlaying = !standalonePlaying;
        const bool en = cachedAppearance.isEnglish();
        standalonePlayBtn.setButtonText(standalonePlaying
                                            ? studiolyric::tr(en, "暂停", "Pause")
                                            : studiolyric::tr(en, "试播", "Play"));
        return true;
    }

    return false;
}

bool StudioLyricAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        if (f.endsWithIgnoreCase(".lrc")
            || f.endsWithIgnoreCase(".yrc")
            || f.endsWithIgnoreCase(".srt")
            || f.endsWithIgnoreCase(".txt"))
            return true;
    }
    return false;
}

void StudioLyricAudioProcessorEditor::fileDragEnter(const juce::StringArray&, int, int)
{
    isDraggingFile = true;
    repaint();
}

void StudioLyricAudioProcessorEditor::fileDragExit(const juce::StringArray&)
{
    isDraggingFile = false;
    repaint();
}

void StudioLyricAudioProcessorEditor::filesDropped(const juce::StringArray& files, int, int)
{
    isDraggingFile = false;

    for (const auto& path : files)
    {
        const juce::File file(path);
        if (file.existsAsFile()
            && (file.hasFileExtension(".lrc")
                || file.hasFileExtension(".yrc")
                || file.hasFileExtension(".srt")
                || file.hasFileExtension(".txt")))
        {
            juce::String err;
            if (audioProcessor.loadLrcFromFile(file, err))
            {
                syncFromProcessorIfNeeded(true);
                showToast(studiolyric::tr(cachedAppearance.isEnglish(), "已导入：", "Loaded: ")
                          + file.getFileName() + "  (" + cachedDoc.detectedFormat + ")");
            }
            else
            {
                showToast(err, true);
            }
            break;
        }
    }

    repaint();
}
