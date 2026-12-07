#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>
#include "Model/LrcParser.h"
#include "Model/AppearanceSettings.h"

namespace studiolyric
{

struct KaraokeRenderContext
{
    double effectiveTimeSec = 0.0;
    double dtSeconds = 1.0 / 60.0;
    bool isPlaying = false;
    bool isRecording = false;
    bool hasHostSync = false;
    bool hasBeatInfo = false;
    double bpm = 120.0;
    double ppqPosition = 0.0;
    double ppqBarStart = 0.0;
    int barNumber = 1;
    int timeSigNum = 4;
    int timeSigDen = 4;
    float offsetMs = 0.0f;
    int manualSingableIndex = -1; // >= 0 时用于无时间戳纯文本歌词的手动翻页提词
    bool isEnglish = false;
};

class KaraokeView final : public juce::Component
{
public:
    explicit KaraokeView(bool isBoothSecondaryWindow = false);
    ~KaraokeView() override = default;

    void setDocument(const LrcDocument& doc);
    void setAppearance(const AppearanceSettings& newSettings);

    // 副屏独立镜像覆写（仅副屏使用，不影响控制室主窗）
    void setLocalMirrorOverride(bool enabled) noexcept
    {
        localMirrorOverride = enabled;
        repaint();
    }
    bool getLocalMirrorOverride() const noexcept { return localMirrorOverride; }

    void updatePlayback(const KaraokeRenderContext& ctx);
    void paint(juce::Graphics& g) override;

private:
    void rebuildSingableIndices();
    int mapRawIndexToSingable(int rawIndex) const noexcept;
    void reloadBackgroundImageIfNeeded();

    void paintBackground(juce::Graphics& g, juce::Rectangle<float> fullBounds) const;
    void paintEmptyState(juce::Graphics& g, juce::Rectangle<float> area) const;
    void paintScrollingLayout(juce::Graphics& g, juce::Rectangle<float> contentArea) const;
    void paintDualLineKtvLayout(juce::Graphics& g, juce::Rectangle<float> contentArea) const;

    void drawHeroKaraokeLine(juce::Graphics& g,
                             const LyricLine& line,
                             juce::Rectangle<float> rowBounds,
                             float baseFontSize,
                             double lineProgress,
                             float alpha) const;
    void drawSecondaryLine(juce::Graphics& g,
                           const LyricLine& line,
                           juce::Rectangle<float> rowBounds,
                           float fontSize,
                           juce::Colour colour,
                           float alpha,
                           bool showGroupTag) const;
    void drawBreathCueMarkers(juce::Graphics& g,
                              const juce::String& text,
                              const juce::Font& font,
                              float textStartX,
                              juce::Rectangle<float> rowBounds,
                              float alpha) const;
    void drawLineBadges(juce::Graphics& g,
                        const LyricLine& line,
                        float centerX,
                        float badgeBottomY,
                        float alpha) const;

    void paintCountdownCue(juce::Graphics& g,
                           juce::Rectangle<float> area,
                           const juce::String& titleText,
                           double countdownSeconds,
                           double totalSeconds,
                           bool isPreCount) const;
    void paintRecTallyOverlay(juce::Graphics& g, juce::Rectangle<float> fullBounds) const;
    void paintBottomProgressAndHud(juce::Graphics& g, juce::Rectangle<float> bounds) const;

    bool boothWindowMode = false;
    bool localMirrorOverride = false;

    LrcDocument document;
    std::vector<int> singableIndices;
    double totalSongDurationSec = 0.0;
    AppearanceSettings settings;

    juce::String cachedImagePath;
    juce::Image cachedBackgroundImage;

    LyricPlaybackState playbackState;
    KaraokeRenderContext renderCtx;

    double smoothedScrollPos = 0.0;
    bool hasInitializedScroll = false;
    double animClockSec = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KaraokeView)
};

} // namespace studiolyric
