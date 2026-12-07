#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"
#include "UI/KaraokeView.h"
#include "UI/LyricEditorView.h"
#include "UI/AppearancePanel.h"
#include "UI/SidebarPanel.h"
#include "UI/BoothWindow.h"
#include "UI/RemoteCastPopup.h"
#include "UI/AboutSupportPopup.h"
#include "UI/PasteLyricsOverlay.h"
#include "UI/TapSyncView.h"

class StudioLyricAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                              public juce::FileDragAndDropTarget,
                                              private juce::Timer
{
public:
    explicit StudioLyricAudioProcessorEditor(StudioLyricAudioProcessor&);
    ~StudioLyricAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;

    // FileDragAndDropTarget
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
    enum class ViewMode
    {
        Karaoke,
        TapSync,
        Edit
    };

    void timerCallback() override;
    void syncFromProcessorIfNeeded(bool force = false);
    void applyAppearanceUpdate(const studiolyric::AppearanceSettings& updated);
    void applyLocalizedText();
    void setViewMode(ViewMode mode);
    void setCleanMode(bool enable);
    void toggleSidebar();
    void toggleAppearancePanel();
    void toggleMirrorQuick();
    void toggleBoothWindow();
    void openRemoteCastPopup();
    void openAboutSupportPopup(juce::Rectangle<int> anchorScreenBounds);
    void openPasteOverlay();
    void stepManualLine(int delta);
    void updateRemoteCastButtonVisual();
    void openImportDialog();
    void openExportDialog();
    void showToast(const juce::String& message, bool isError = false);
    double computeCurrentEffectiveTime() const noexcept;
    void updateStandaloneSeekRange();

    StudioLyricAudioProcessor& audioProcessor;
    studiolyric::StudioLookAndFeel studioLookAndFeel;

    ViewMode currentMode = ViewMode::Karaoke;
    bool showAppearancePanel = false;
    bool isDraggingFile = false;
    bool hasHostSync = false;

    uint64_t lastKnownRevision = 0;
    studiolyric::AppearanceSettings cachedAppearance;
    studiolyric::LrcDocument cachedDoc;

    double lastTimerMs = 0.0;
    double smoothedBaseTimeSec = 0.0;
    uint64_t lastHostCounter = 0;

    // Standalone 独立试播状态（接入 DAW 后自动隐藏并切换为宿主驱动）
    bool standalonePlaying = false;
    bool standaloneSimRec = false;
    double standaloneTimeSec = 0.0;
    bool suppressStandaloneSeek = false;
    int manualSingableIndex = 0;

    // 顶部现代胶囊主工具栏
    juce::TextButton sidebarToggleBtn;
    juce::TextButton singModeBtn;
    juce::TextButton tapModeBtn;
    juce::TextButton editModeBtn;
    juce::TextButton pasteBtn;
    juce::TextButton importBtn;
    juce::TextButton exportBtn;
    juce::Label offsetLabel;
    juce::Slider offsetSlider;
    juce::TextButton offsetResetBtn;
    juce::TextButton boothWindowBtn;
    juce::TextButton remoteCastBtn;
    juce::TextButton mirrorQuickBtn;
    juce::TextButton appearanceToggleBtn;
    juce::TextButton cleanModeBtn;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> offsetAttachment;

    // 纯净模式下的右上角微弱悬浮退出按钮
    juce::TextButton exitCleanModeBtn;

    // Standalone 底部试播控制条
    juce::TextButton standalonePlayBtn;
    juce::TextButton standaloneResetBtn;
    juce::TextButton standaloneRecSimBtn;
    juce::Slider standaloneSeekSlider;
    juce::Label standaloneInfoLabel;

    // 核心子面板与独立副屏窗口
    studiolyric::SidebarPanel sidebarPanel;
    studiolyric::AppearancePanel appearancePanel;
    studiolyric::KaraokeView karaokeView;
    studiolyric::TapSyncView tapSyncView;
    studiolyric::LyricEditorView lyricEditorView;
    studiolyric::PasteLyricsOverlay pasteOverlay;
    std::unique_ptr<studiolyric::BoothWindow> boothWindow;

    std::unique_ptr<juce::FileChooser> activeFileChooser;

    juce::String toastMessage;
    bool toastIsError = false;
    double toastExpireMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StudioLyricAudioProcessorEditor)
};
