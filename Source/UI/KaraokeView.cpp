#include "KaraokeView.h"
#include "LookAndFeel.h"

#include <algorithm>
#include <cmath>

namespace studiolyric
{

KaraokeView::KaraokeView(bool isBoothSecondaryWindow)
    : boothWindowMode(isBoothSecondaryWindow)
{
    setOpaque(true);
}

void KaraokeView::setDocument(const LrcDocument& doc)
{
    document = doc;
    rebuildSingableIndices();
    hasInitializedScroll = false;
    repaint();
}

void KaraokeView::setAppearance(const AppearanceSettings& newSettings)
{
    settings = newSettings;
    reloadBackgroundImageIfNeeded();
    repaint();
}

void KaraokeView::reloadBackgroundImageIfNeeded()
{
    if (settings.backgroundMode != BackgroundMode::CustomImage || settings.backgroundImagePath.isEmpty())
    {
        cachedImagePath.clear();
        cachedBackgroundImage = {};
        return;
    }

    if (cachedImagePath == settings.backgroundImagePath && cachedBackgroundImage.isValid())
        return;

    cachedImagePath = settings.backgroundImagePath;
    const juce::File imgFile(cachedImagePath);
    if (imgFile.existsAsFile())
        cachedBackgroundImage = juce::ImageFileFormat::loadFrom(imgFile);
    else
        cachedBackgroundImage = {};
}

void KaraokeView::rebuildSingableIndices()
{
    singableIndices.clear();
    singableIndices.reserve(document.lines.size());
    totalSongDurationSec = 0.0;

    for (int i = 0; i < static_cast<int>(document.lines.size()); ++i)
    {
        const auto& l = document.lines[static_cast<size_t>(i)];
        if (l.text.trim().isNotEmpty())
            singableIndices.push_back(i);

        totalSongDurationSec = std::max(totalSongDurationSec, l.timeSeconds + 4.0);
        if (l.hasWordTiming())
            totalSongDurationSec = std::max(totalSongDurationSec, l.words.back().endSeconds + 2.0);
    }
}

int KaraokeView::mapRawIndexToSingable(int rawIndex) const noexcept
{
    if (rawIndex < 0)
        return -1;

    for (int i = 0; i < static_cast<int>(singableIndices.size()); ++i)
    {
        if (singableIndices[static_cast<size_t>(i)] == rawIndex)
            return i;
    }
    return -1;
}

void KaraokeView::updatePlayback(const KaraokeRenderContext& ctx)
{
    renderCtx = ctx;
    animClockSec += std::clamp(ctx.dtSeconds, 0.001, 0.1);

    const bool isUntimedDoc = !document.lines.empty() && !document.hasAnyTimedLine();
    if (isUntimedDoc && !singableIndices.empty())
    {
        const int clampedIdx = std::clamp(ctx.manualSingableIndex >= 0 ? ctx.manualSingableIndex : 0,
                                          0,
                                          static_cast<int>(singableIndices.size()) - 1);
        playbackState = {};
        playbackState.currentIndex = singableIndices[static_cast<size_t>(clampedIdx)];
        playbackState.lineProgress = 1.0;
    }
    else
    {
        const int beatsPerBar = std::clamp(ctx.timeSigNum, 2, 8);
        const double beatDur = (60.0 / std::max(20.0, ctx.bpm)) * (4.0 / std::max(1, ctx.timeSigDen));
        const double cueWindowSec = (settings.showBeatCountdown && ctx.bpm > 1.0)
            ? std::clamp(static_cast<double>(beatsPerBar) * beatDur + 0.12, 1.5, 5.0)
            : LrcParser::kDefaultCueWindowSeconds;

        playbackState = LrcParser::evaluatePlayback(document.lines, ctx.effectiveTimeSec, cueWindowSec);
    }

    double targetPos = 0.0;
    if (playbackState.currentIndex >= 0)
    {
        const int singableIdx = mapRawIndexToSingable(playbackState.currentIndex);
        if (singableIdx >= 0)
            targetPos = static_cast<double>(singableIdx);
    }

    if (!hasInitializedScroll || std::abs(targetPos - smoothedScrollPos) > 2.5)
    {
        smoothedScrollPos = targetPos;
        hasInitializedScroll = true;
    }
    else
    {
        const double safeDt = std::clamp(ctx.dtSeconds, 0.001, 0.1);
        const double alpha = 1.0 - std::exp(-11.5 * safeDt);
        smoothedScrollPos += (targetPos - smoothedScrollPos) * alpha;
        if (std::abs(targetPos - smoothedScrollPos) < 0.0005)
            smoothedScrollPos = targetPos;
    }

    repaint();
}

void KaraokeView::paint(juce::Graphics& g)
{
    const auto fullBounds = getLocalBounds().toFloat();
    const bool hideChrome = boothWindowMode || settings.cleanMode;
    const bool mirrorActive = boothWindowMode ? (settings.mirrorHorizontal ^ localMirrorOverride) : settings.mirrorHorizontal;

    paintBackground(g, fullBounds);

    // 提词内容层（受镜像翻转控制）
    {
        g.saveState();
        if (mirrorActive)
        {
            g.addTransform(juce::AffineTransform::scale(-1.0f, 1.0f).translated(fullBounds.getWidth(), 0.0f));
        }

        if (singableIndices.empty())
        {
            paintEmptyState(g, fullBounds.reduced(36.0f));
        }
        else
        {
            // 顶部歌曲名称与当前段落轻标（非纯净且非副屏时显示，副屏仅保留极简居中歌词）
            if (!hideChrome)
            {
                juce::String headerText;
                if (document.metadata.title.isNotEmpty())
                {
                    headerText = document.metadata.title;
                    if (document.metadata.artist.isNotEmpty())
                        headerText << "  ·  " << document.metadata.artist;
                }
                else if (document.sourceFileName.isNotEmpty())
                {
                    headerText = document.sourceFileName;
                }

                if (headerText.isNotEmpty())
                {
                    g.setColour(settings.unsungColour.withAlpha(0.55f));
                    g.setFont(makeStudioFont(13.5f, false));
                    g.drawText(headerText,
                               fullBounds.withHeight(26.0f).translated(0.0f, 10.0f),
                               juce::Justification::centred,
                               true);
                }
            }

            auto contentArea = fullBounds;
            if (!hideChrome)
                contentArea = contentArea.withTrimmedBottom(34.0f);

            if (settings.layoutMode == LayoutMode::DualLineKtv)
                paintDualLineKtvLayout(g, contentArea);
            else
                paintScrollingLayout(g, contentArea);

            // 仅在「前奏后进主歌」或「真实间奏后唱歌前」的临唱窗口内才显示倒数提示
            if (playbackState.isPreCount || playbackState.isInterlude)
            {
                const float cueWidth = std::min(460.0f, fullBounds.getWidth() - 48.0f);
                const float cueHeight = 66.0f;
                const float cueY = std::max(40.0f, fullBounds.getY() + (renderCtx.isRecording ? 48.0f : 38.0f));

                const juce::Rectangle<float> cueArea(
                    fullBounds.getCentreX() - cueWidth * 0.5f,
                    cueY,
                    cueWidth,
                    cueHeight);

                const bool en = settings.isEnglish();
                const auto label = playbackState.isPreCount
                    ? tr(en, "准备进唱", "GET READY")
                    : tr(en, "间奏倒数", "INTERLUDE");

                paintCountdownCue(g, cueArea, label, playbackState.countdownSeconds, playbackState.interludeTotalSec, playbackState.isPreCount);
            }
        }

        g.restoreState();
    }

    // 宿主 REC 录音红灯（Tally Light，不受镜像反转文字影响，确保始终清晰易读）
    if (renderCtx.isRecording)
        paintRecTallyOverlay(g, fullBounds);

    // 底部极细进度条与录音棚 HUD（纯净模式和副屏隐藏，副屏保留 2px 极细底线）
    if (!hideChrome)
    {
        paintBottomProgressAndHud(g, fullBounds);
    }
    else if (totalSongDurationSec > 0.1 && !singableIndices.empty())
    {
        const float ratio = static_cast<float>(std::clamp(renderCtx.effectiveTimeSec / totalSongDurationSec, 0.0, 1.0));
        g.setColour(settings.highlightColour.withAlpha(0.55f));
        g.fillRect(0.0f, fullBounds.getBottom() - 2.5f, fullBounds.getWidth() * ratio, 2.5f);
    }
}

void KaraokeView::paintBackground(juce::Graphics& g, juce::Rectangle<float> fullBounds) const
{
    if (settings.backgroundMode == BackgroundMode::CustomImage && cachedBackgroundImage.isValid())
    {
        g.drawImage(cachedBackgroundImage, fullBounds, juce::RectanglePlacement::fillDestination);
        g.setColour(juce::Colours::black.withAlpha(settings.backgroundDimAmount));
        g.fillRect(fullBounds);
        return;
    }

    if (settings.backgroundMode == BackgroundMode::Solid)
    {
        g.setColour(settings.backgroundColour);
        g.fillRect(fullBounds);
        return;
    }

    // 现代录音棚环境光径向渐变
    juce::ColourGradient bgGrad(
        settings.backgroundSecondaryColour,
        fullBounds.getCentreX(), fullBounds.getCentreY() * 0.85f,
        settings.backgroundColour,
        fullBounds.getX(), fullBounds.getBottom(),
        true);
    g.setGradientFill(bgGrad);
    g.fillRect(fullBounds);
}

void KaraokeView::paintScrollingLayout(juce::Graphics& g, juce::Rectangle<float> contentArea) const
{
    const float horizontalMargin = std::max(34.0f, contentArea.getWidth() * 0.055f);
    const float textAreaWidth = std::max(200.0f, contentArea.getWidth() - horizontalMargin * 2.0f);
    // 为放大的正在演唱行预留更舒展的纵向呼吸空间
    const float rowStep = settings.fontSize * std::max(1.38f, settings.lineSpacing * 1.08f);
    const float centerY = contentArea.getCentreY() + (playbackState.isBeforeFirstLine ? rowStep * 0.24f : 0.0f);

    const int activeSingableIdx = mapRawIndexToSingable(playbackState.currentIndex);
    const int nextSingableIdx = mapRawIndexToSingable(playbackState.nextSingableIndex);

    const int minVisible = std::max(0, static_cast<int>(std::floor(smoothedScrollPos)) - 2);
    const int maxVisible = std::min(static_cast<int>(singableIndices.size()) - 1,
                                    static_cast<int>(std::ceil(smoothedScrollPos)) + 3);

    for (int sIdx = minVisible; sIdx <= maxVisible; ++sIdx)
    {
        const double relOffset = static_cast<double>(sIdx) - smoothedScrollPos;
        if (relOffset < -1.55 || relOffset > 2.55)
            continue;

        const float yCenter = centerY + static_cast<float>(relOffset) * rowStep;
        const float dist = static_cast<float>(std::abs(relOffset));
        const auto& line = document.lines[static_cast<size_t>(singableIndices[static_cast<size_t>(sIdx)])];

        const bool isActiveHero = (!playbackState.isBeforeFirstLine && sIdx == activeSingableIdx);

        if (isActiveHero && dist < 0.75f)
        {
            // 正在演唱行显著放大（最高 1.20x）并随切句平滑弹性过渡，与上下预览句拉开清晰层级
            const float focusFactor = std::clamp(1.0f - dist / 0.75f, 0.0f, 1.0f);
            const float heroScale = 0.92f + 0.28f * focusFactor;
            const float heroFontSize = settings.fontSize * heroScale;
            const float rowHeight = heroFontSize * 1.48f;
            const juce::Rectangle<float> rowBounds(horizontalMargin, yCenter - rowHeight * 0.5f, textAreaWidth, rowHeight);

            drawHeroKaraokeLine(g, line, rowBounds, heroFontSize, playbackState.lineProgress, 1.0f);
        }
        else
        {
            // 上下非当前预览句：进一步收细字号、压暗饱和度与明度，与当前行拉开显著区隔
            float scale = 0.58f;
            float alpha = 0.48f;
            const auto mutedPreviewCol = settings.unsungColour.withMultipliedSaturation(0.65f);
            juce::Colour colour = mutedPreviewCol;
            bool showTag = false;

            if (playbackState.isBeforeFirstLine && sIdx == 0)
            {
                scale = 0.92f;
                alpha = 0.94f;
                showTag = true;
                colour = settings.isLightTheme()
                    ? juce::Colour(0xFF1E293B)
                    : settings.unsungColour.interpolatedWith(juce::Colours::white, 0.55f);
                if (playbackState.isPreCount && playbackState.countdownSeconds <= 3.0)
                {
                    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(playbackState.countdownSeconds) * juce::MathConstants<float>::twoPi);
                    colour = colour.interpolatedWith(settings.highlightColour, 0.30f + 0.40f * pulse);
                }
            }
            else if (relOffset < 0.0)
            {
                // 前一句（已唱）：柔和淡退
                scale = 0.54f;
                alpha = std::clamp(0.34f * (1.55f - dist), 0.0f, 0.34f);
                colour = mutedPreviewCol.interpolatedWith(settings.highlightColour, 0.25f);
            }
            else
            {
                const bool isUpcomingAfterInterlude = playbackState.isInterlude && (sIdx == nextSingableIdx);
                if (relOffset <= 1.2)
                {
                    scale = isUpcomingAfterInterlude ? 0.74f : 0.62f;
                    alpha = isUpcomingAfterInterlude ? 0.86f : 0.56f;
                    showTag = (line.group != SingerGroup::None);
                    if (isUpcomingAfterInterlude && playbackState.countdownSeconds <= 3.0)
                    {
                        const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(playbackState.countdownSeconds) * juce::MathConstants<float>::twoPi);
                        colour = mutedPreviewCol.interpolatedWith(settings.highlightColour, 0.30f + 0.40f * pulse);
                    }
                }
                else
                {
                    scale = 0.48f;
                    alpha = std::clamp(0.30f * (2.55f - dist), 0.0f, 0.30f);
                }
            }

            if (alpha > 0.02f)
            {
                const float rowHeight = settings.fontSize * scale * 1.45f;
                const juce::Rectangle<float> rowBounds(horizontalMargin, yCenter - rowHeight * 0.5f, textAreaWidth, rowHeight);
                drawSecondaryLine(g, line, rowBounds, settings.fontSize * scale, colour, alpha, showTag);
            }
        }
    }
}

void KaraokeView::paintDualLineKtvLayout(juce::Graphics& g, juce::Rectangle<float> contentArea) const
{
    const float horizontalMargin = std::max(38.0f, contentArea.getWidth() * 0.06f);
    const float textAreaWidth = std::max(220.0f, contentArea.getWidth() - horizontalMargin * 2.0f);
    const float verticalGap = std::max(settings.fontSize * settings.lineSpacing * 0.72f, 56.0f);
    const float centerY = contentArea.getCentreY() + 14.0f;

    const float topCenterY = centerY - verticalGap;
    const float bottomCenterY = centerY + verticalGap;

    const int totalSingable = static_cast<int>(singableIndices.size());
    const int activeSingableIdx = mapRawIndexToSingable(playbackState.currentIndex);

    int topLineSingable = -1;
    int bottomLineSingable = -1;
    bool topIsHero = false;
    bool bottomIsHero = false;

    if (playbackState.isBeforeFirstLine || activeSingableIdx < 0)
    {
        topLineSingable = (totalSingable > 0) ? 0 : -1;
        bottomLineSingable = (totalSingable > 1) ? 1 : -1;
    }
    else if (activeSingableIdx % 2 == 0)
    {
        // 偶数句在上方主唱，下方静候下一句（奇数句）
        topLineSingable = activeSingableIdx;
        bottomLineSingable = (activeSingableIdx + 1 < totalSingable) ? (activeSingableIdx + 1) : -1;
        topIsHero = true;
    }
    else
    {
        // 奇数句在下方主唱，上方静候下一句（偶数句）
        bottomLineSingable = activeSingableIdx;
        topLineSingable = (activeSingableIdx + 1 < totalSingable) ? (activeSingableIdx + 1) : -1;
        bottomIsHero = true;
    }

    auto renderSlot = [&](int singableIdx, float slotCenterY, bool isHero) {
        if (singableIdx < 0 || singableIdx >= totalSingable)
            return;

        const auto& line = document.lines[static_cast<size_t>(singableIndices[static_cast<size_t>(singableIdx)])];
        if (isHero)
        {
            const float heroFont = settings.fontSize * 1.16f;
            const float rowH = heroFont * 1.48f;
            const juce::Rectangle<float> bounds(horizontalMargin, slotCenterY - rowH * 0.5f, textAreaWidth, rowH);
            drawHeroKaraokeLine(g, line, bounds, heroFont, playbackState.lineProgress, 1.0f);
        }
        else
        {
            const float previewFont = settings.fontSize * 0.68f;
            const float rowH = previewFont * 1.48f;
            const juce::Rectangle<float> bounds(horizontalMargin, slotCenterY - rowH * 0.5f, textAreaWidth, rowH);
            drawSecondaryLine(g, line, bounds, previewFont, settings.unsungColour.withMultipliedSaturation(0.65f), 0.62f, true);
        }
    };

    renderSlot(topLineSingable, topCenterY, topIsHero);
    renderSlot(bottomLineSingable, bottomCenterY, bottomIsHero);
}

void KaraokeView::drawHeroKaraokeLine(juce::Graphics& g,
                                      const LyricLine& line,
                                      juce::Rectangle<float> rowBounds,
                                      float baseFontSize,
                                      double lineProgress,
                                      float alpha) const
{
    if (line.text.isEmpty())
        return;

    const auto accentColour = singerGroupColour(line.group, settings.highlightColour);
    const bool isLight = settings.isLightTheme();

    float fittedSize = baseFontSize;
    auto font = makeStudioFont(fittedSize, true);
    float textW = measureTextWidth(font, line.text);

    const float maxAllowedW = std::max(140.0f, rowBounds.getWidth() - 28.0f);
    if (textW > maxAllowedW && textW > 1.0f)
    {
        fittedSize = std::max(16.0f, fittedSize * (maxAllowedW / textW));
        font = makeStudioFont(fittedSize, true);
        textW = std::min(maxAllowedW, measureTextWidth(font, line.text));
    }

    const float textStartX = rowBounds.getCentreX() - textW * 0.5f;

    // 正在演唱行柔和聚光聚焦底衬（与周围预览句在视觉层次上彻底区分）
    const float spotlightW = std::min(rowBounds.getWidth(), textW + 58.0f);
    const juce::Rectangle<float> spotlightRect(
        rowBounds.getCentreX() - spotlightW * 0.5f,
        rowBounds.getY() - 2.0f,
        spotlightW,
        rowBounds.getHeight() + 4.0f);
    g.setColour(accentColour.withAlpha((isLight ? 0.08f : 0.09f) * alpha));
    g.fillRoundedRectangle(spotlightRect, 14.0f);

    // XM Lyrics Mate 风格：当前句左侧高辨识度发光强调竖条
    const float barH = std::max(24.0f, fittedSize * 0.76f);
    const float barX = std::max(rowBounds.getX(), textStartX - 20.0f);
    const juce::Rectangle<float> accentBar(barX, rowBounds.getCentreY() - barH * 0.5f, 5.0f, barH);
    g.setColour(accentColour.withAlpha(0.32f * alpha));
    g.fillRoundedRectangle(accentBar.expanded(3.0f, 2.5f), 4.0f);
    g.setColour(accentColour.withAlpha(0.98f * alpha));
    g.fillRoundedRectangle(accentBar, 2.5f);

    // 上方徽章：段落 / 歌手分组 / 声乐批注
    drawLineBadges(g, line, rowBounds.getCentreX(), rowBounds.getY() - 4.0f, alpha);

    g.setFont(font);

    // 模式 1：整行直接全亮（无扫色，不受逐字误差干扰，也用于未打轴纯文本手动翻页模式）
    const bool wholeLineHighlight = (settings.highlightMode == HighlightMode::WholeLine) || (!line.hasTimestamp);
    if (wholeLineHighlight)
    {
        if (!isLight)
        {
            g.setColour(accentColour.withAlpha(0.24f * alpha));
            g.drawText(line.text, rowBounds.translated(0.0f, 2.0f), juce::Justification::centred, false);
            g.drawText(line.text, rowBounds.translated(0.0f, -1.0f), juce::Justification::centred, false);
        }
        g.setColour(accentColour.withAlpha(alpha));
        g.drawText(line.text, rowBounds, juce::Justification::centred, false);
        drawBreathCueMarkers(g, line.text, font, textStartX, rowBounds, alpha);
        return;
    }

    // 模式 2 / 3：底层未唱明亮色 + 顶层双层裁剪高亮扫色
    const auto activeUnsungCol = isLight
        ? juce::Colour(0xFF1E293B)
        : settings.unsungColour.interpolatedWith(juce::Colours::white, 0.76f);
    g.setColour(activeUnsungCol.withAlpha(0.96f * alpha));
    g.drawText(line.text, rowBounds, juce::Justification::centred, false);

    // 计算扫色宽度：优先使用逐字精确时间戳，否则使用行级平滑插值
    float sweepWidth = textW * static_cast<float>(std::clamp(lineProgress, 0.0, 1.0));
    if (settings.highlightMode == HighlightMode::WordByWord && line.hasWordTiming())
    {
        const auto wp = LrcParser::evaluateWordProgress(line, renderCtx.effectiveTimeSec, playbackState.currentLineEndSec);
        if (wp.activeWordIndex < 0)
        {
            sweepWidth = 0.0f;
        }
        else if (wp.activeWordIndex >= static_cast<int>(line.words.size()))
        {
            sweepWidth = textW;
        }
        else
        {
            juce::String prefix;
            for (int i = 0; i < wp.activeWordIndex; ++i)
                prefix << line.words[static_cast<size_t>(i)].text;

            const auto& activeWord = line.words[static_cast<size_t>(wp.activeWordIndex)].text;
            const float prefixW = measureTextWidth(font, prefix);
            const float afterWordW = measureTextWidth(font, prefix + activeWord);
            sweepWidth = std::clamp(
                prefixW + (afterWordW - prefixW) * static_cast<float>(wp.activeWordFraction),
                0.0f,
                textW);
        }
    }

    // 顶层：精准双层裁剪高亮扫色
    if (sweepWidth > 0.5f)
    {
        const juce::Rectangle<float> clipRect(
            textStartX - 6.0f,
            rowBounds.getY() - 8.0f,
            sweepWidth + 6.0f,
            rowBounds.getHeight() + 16.0f);

        g.saveState();
        g.reduceClipRegion(clipRect.getSmallestIntegerContainer());

        if (!isLight)
        {
            g.setColour(accentColour.withAlpha(0.24f * alpha));
            g.drawText(line.text, rowBounds.translated(0.0f, 2.0f), juce::Justification::centred, false);
            g.drawText(line.text, rowBounds.translated(0.0f, -1.0f), juce::Justification::centred, false);
        }

        g.setColour(accentColour.withAlpha(alpha));
        g.drawText(line.text, rowBounds, juce::Justification::centred, false);

        g.restoreState();
    }

    // 行内换气点标记（∨ / V）高亮提示
    drawBreathCueMarkers(g, line.text, font, textStartX, rowBounds, alpha);
}

void KaraokeView::drawSecondaryLine(juce::Graphics& g,
                                    const LyricLine& line,
                                    juce::Rectangle<float> rowBounds,
                                    float fontSize,
                                    juce::Colour colour,
                                    float alpha,
                                    bool showGroupTag) const
{
    if (line.text.isEmpty())
        return;

    juce::String displayText = line.text;
    if (showGroupTag && line.group != SingerGroup::None)
        displayText = "[" + singerGroupLabel(line.group, settings.isEnglish()) + "]  " + displayText;

    float fitted = fontSize;
    auto font = makeStudioFont(fitted, false);
    const float measuredW = measureTextWidth(font, displayText);
    if (measuredW > rowBounds.getWidth() && measuredW > 1.0f)
    {
        fitted = std::max(13.0f, fitted * (rowBounds.getWidth() / measuredW));
        font = makeStudioFont(fitted, false);
    }

    g.setFont(font);
    g.setColour(colour.withAlpha(alpha));
    g.drawText(displayText, rowBounds, juce::Justification::centred, false);
}

void KaraokeView::drawBreathCueMarkers(juce::Graphics& g,
                                       const juce::String& text,
                                       const juce::Font& font,
                                       float textStartX,
                                       juce::Rectangle<float> rowBounds,
                                       float alpha) const
{
    // 识别中文录音棚常用换气符号 ∨ (U+2228) 或 ˇ (U+02C7)
    const juce::String breathSymbol = juce::String::fromUTF8("∨");
    int searchFrom = 0;

    while (searchFrom < text.length())
    {
        const int idx = text.indexOf(searchFrom, breathSymbol);
        if (idx < 0)
            break;

        const float beforeW = measureTextWidth(font, text.substring(0, idx));
        const float symW = measureTextWidth(font, breathSymbol);
        const float cx = textStartX + beforeW + symW * 0.5f;
        const float topY = rowBounds.getY() + 2.0f;

        g.setColour(juce::Colour(0xFFFB923C).withAlpha(0.95f * alpha));
        juce::Path vPath;
        vPath.startNewSubPath(cx - 5.5f, topY);
        vPath.lineTo(cx, topY + 7.5f);
        vPath.lineTo(cx + 5.5f, topY);
        g.strokePath(vPath, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        searchFrom = idx + breathSymbol.length();
    }
}

void KaraokeView::drawLineBadges(juce::Graphics& g,
                                 const LyricLine& line,
                                 float centerX,
                                 float badgeBottomY,
                                 float alpha) const
{
    struct PillItem
    {
        juce::String text;
        juce::Colour colour;
    };

    std::vector<PillItem> pills;
    if (line.section.isNotEmpty())
        pills.push_back({ line.section, settings.unsungColour });
    if (line.group != SingerGroup::None)
        pills.push_back({ singerGroupLabel(line.group, settings.isEnglish()), singerGroupColour(line.group, settings.highlightColour) });
    if (line.vocalNote.isNotEmpty())
        pills.push_back({ juce::String::fromUTF8("♫ ") + line.vocalNote, juce::Colour(0xFF34D399) });

    if (pills.empty())
        return;

    const auto badgeFont = makeStudioFont(12.0f, true);
    const float pillH = 21.0f;
    const float gap = 8.0f;

    float totalW = 0.0f;
    std::vector<float> widths;
    widths.reserve(pills.size());
    for (const auto& p : pills)
    {
        const float w = measureTextWidth(badgeFont, p.text) + 18.0f;
        widths.push_back(w);
        totalW += w;
    }
    totalW += gap * static_cast<float>(pills.size() - 1);

    float x = centerX - totalW * 0.5f;
    const float y = badgeBottomY - pillH;
    g.setFont(badgeFont);

    for (size_t i = 0; i < pills.size(); ++i)
    {
        const juce::Rectangle<float> rect(x, y, widths[i], pillH);
        g.setColour(pills[i].colour.withAlpha(0.18f * alpha));
        g.fillRoundedRectangle(rect, pillH * 0.5f);
        g.setColour(pills[i].colour.withAlpha(0.75f * alpha));
        g.drawRoundedRectangle(rect, pillH * 0.5f, 1.0f);
        g.drawText(pills[i].text, rect, juce::Justification::centred, false);
        x += widths[i] + gap;
    }
}

void KaraokeView::paintCountdownCue(juce::Graphics& g,
                                    juce::Rectangle<float> area,
                                    const juce::String& titleText,
                                    double countdownSeconds,
                                    double totalSeconds,
                                    bool isPreCount) const
{
    const bool useBeatMode = settings.showBeatCountdown && renderCtx.bpm > 1.0;
    const int beatsPerBar = std::clamp(renderCtx.timeSigNum, 2, 8);
    const double beatDurationSec = (60.0 / std::max(20.0, renderCtx.bpm)) * (4.0 / std::max(1, renderCtx.timeSigDen));
    const double beatsRemaining = countdownSeconds / std::max(0.05, beatDurationSec);

    const bool inUrgentBeatWindow = useBeatMode && (beatsRemaining <= static_cast<double>(beatsPerBar) + 0.15);
    const bool inUrgentSecWindow = !useBeatMode && (countdownSeconds <= 5.0);
    const bool inUrgentWindow = inUrgentBeatWindow || inUrgentSecWindow;
    const bool inFinalCue = (useBeatMode ? (beatsRemaining <= 1.15) : (countdownSeconds <= 1.15));

    const bool isLight = settings.isLightTheme();
    const auto pillBg = isLight
        ? juce::Colour(0xE8FFFFFF)
        : settings.backgroundColour.brighter(0.16f).withAlpha(0.88f);
    g.setColour(pillBg);
    g.fillRoundedRectangle(area, 16.0f);

    const auto borderCol = inUrgentWindow
        ? settings.highlightColour.withAlpha(inFinalCue ? 0.96f : 0.70f)
        : settings.unsungColour.withAlpha(0.35f);
    g.setColour(borderCol);
    g.drawRoundedRectangle(area, 16.0f, inFinalCue ? 2.2f : 1.2f);

    auto topRow = area.reduced(16.0f, 8.0f).removeFromTop(22.0f);
    g.setFont(makeStudioFont(13.5f, true));
    g.setColour(inUrgentWindow ? settings.highlightColour : settings.unsungColour);

    const bool en = settings.isEnglish();
    juce::String caption = titleText;
    if (useBeatMode && inUrgentBeatWindow)
    {
        const int beatInt = std::clamp(static_cast<int>(std::ceil(beatsRemaining)), 1, beatsPerBar);
        if (en)
        {
            caption << "  ·  " << beatInt << (beatInt == 1 ? " beat" : " beats")
                    << " (" << juce::String(countdownSeconds, 1) << "s)";
            if (isPreCount && beatInt <= 2)
                caption << "  ·  Breathe";
        }
        else
        {
            caption << juce::String::fromUTF8("  ·  剩 ") << beatInt << juce::String::fromUTF8(" 拍")
                    << " (" << juce::String(countdownSeconds, 1) << "s)";
            if (isPreCount && beatInt <= 2)
                caption << juce::String::fromUTF8("  ·  吸气进唱");
        }
    }
    else if (useBeatMode)
    {
        const int barsLeft = std::max(1, static_cast<int>(std::ceil(beatsRemaining / static_cast<double>(beatsPerBar))));
        if (en)
        {
            caption << "  ·  ~" << barsLeft << (barsLeft == 1 ? " bar  (" : " bars  (")
                    << juce::String(countdownSeconds, 1) << "s)";
        }
        else
        {
            caption << juce::String::fromUTF8("  ·  约 ") << barsLeft << juce::String::fromUTF8(" 小节  (")
                    << juce::String(countdownSeconds, 1) << "s)";
        }
    }
    else
    {
        caption << "  " << juce::String(countdownSeconds, 1) << " s";
    }
    g.drawText(caption, topRow, juce::Justification::centred, false);

    auto bottomRow = area.reduced(22.0f, 8.0f).removeFromBottom(22.0f);

    if (inUrgentWindow)
    {
        const int dotCount = useBeatMode ? beatsPerBar : 5;
        const int litDots = useBeatMode
            ? std::clamp(static_cast<int>(std::ceil(beatsRemaining)), 0, dotCount)
            : std::clamp(static_cast<int>(std::ceil(countdownSeconds)), 0, dotCount);
        const float frac = useBeatMode
            ? static_cast<float>(beatsRemaining - std::floor(beatsRemaining))
            : static_cast<float>(countdownSeconds - std::floor(countdownSeconds));

        const float dotDiameter = 13.0f;
        const float spacing = 26.0f;
        const float totalDotsW = dotDiameter * static_cast<float>(dotCount) + spacing * static_cast<float>(dotCount - 1);
        const float startX = bottomRow.getCentreX() - totalDotsW * 0.5f;
        const float cy = bottomRow.getCentreY();

        for (int i = 0; i < dotCount; ++i)
        {
            const bool isLit = (i < litDots);
            const bool isActiveTick = (i == litDots - 1);
            const bool isDownbeat = (useBeatMode && i == 0);

            const float cx = startX + static_cast<float>(i) * (dotDiameter + spacing) + dotDiameter * 0.5f;
            float r = dotDiameter * (isDownbeat ? 0.58f : 0.48f);

            if (isLit)
            {
                if (isActiveTick)
                {
                    r *= (1.05f + 0.22f * frac);
                    g.setColour(settings.highlightColour.withAlpha(0.30f));
                    g.fillEllipse(cx - r * 1.65f, cy - r * 1.65f, r * 3.3f, r * 3.3f);
                }
                g.setColour(isDownbeat ? juce::Colour(0xFFFFD166) : settings.highlightColour);
                g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
            }
            else
            {
                g.setColour(settings.unsungColour.withAlpha(0.28f));
                g.fillEllipse(cx - r * 0.8f, cy - r * 0.8f, r * 1.6f, r * 1.6f);
            }
        }
    }
    else
    {
        const float barH = 6.0f;
        const auto barRect = juce::Rectangle<float>(bottomRow.getX(), bottomRow.getCentreY() - barH * 0.5f, bottomRow.getWidth(), barH);
        g.setColour(settings.unsungColour.withAlpha(0.22f));
        g.fillRoundedRectangle(barRect, 3.0f);

        const double denom = std::max(0.1, totalSeconds);
        const float ratio = static_cast<float>(std::clamp(1.0 - (countdownSeconds / denom), 0.0, 1.0));
        g.setColour(settings.highlightColour.withAlpha(0.82f));
        g.fillRoundedRectangle(barRect.withWidth(barRect.getWidth() * ratio), 3.0f);
    }
}

void KaraokeView::paintRecTallyOverlay(juce::Graphics& g, juce::Rectangle<float> fullBounds) const
{
    const float pulse = 0.55f + 0.45f * std::sin(static_cast<float>(animClockSec) * 4.5f);
    const auto recRed = juce::Colour(0xFFEF4444);

    // 窗口四周克制柔和的 REC 呼吸光边
    g.setColour(recRed.withAlpha(0.30f * pulse));
    g.drawRect(fullBounds.reduced(1.5f), 4.0f);
    g.setColour(recRed.withAlpha(0.85f * pulse));
    g.drawRect(fullBounds.reduced(0.5f), 1.5f);

    // 左上角醒目 ON AIR 录音徽章
    const juce::Rectangle<float> pill(16.0f, 12.0f, 114.0f, 26.0f);
    g.setColour(juce::Colour(0xDD7F1D1D));
    g.fillRoundedRectangle(pill, 13.0f);
    g.setColour(recRed.withAlpha(0.95f));
    g.drawRoundedRectangle(pill, 13.0f, 1.2f);

    g.setColour(recRed.brighter(0.25f).withAlpha(0.45f + 0.55f * pulse));
    g.fillEllipse(pill.getX() + 10.0f, pill.getCentreY() - 4.0f, 8.0f, 8.0f);

    g.setFont(makeStudioFont(12.0f, true));
    g.setColour(juce::Colours::white);
    g.drawText("REC  ON AIR", pill.withTrimmedLeft(22.0f), juce::Justification::centredLeft, false);
}

void KaraokeView::paintEmptyState(juce::Graphics& g, juce::Rectangle<float> area) const
{
    const float cardW = std::min(580.0f, area.getWidth());
    const float cardH = std::min(230.0f, area.getHeight());
    const auto card = juce::Rectangle<float>(area.getCentreX() - cardW * 0.5f, area.getCentreY() - cardH * 0.5f, cardW, cardH);

    const bool isLight = settings.isLightTheme();
    g.setColour(isLight ? juce::Colour(0xD8FFFFFF) : settings.backgroundColour.brighter(0.08f));
    g.fillRoundedRectangle(card, 18.0f);

    juce::Path borderPath;
    borderPath.addRoundedRectangle(card, 18.0f);
    const float dashes[] = { 8.0f, 6.0f };
    juce::Path dashedPath;
    juce::PathStrokeType(1.6f).createDashedStroke(dashedPath, borderPath, dashes, 2);
    g.setColour(settings.highlightColour.withAlpha(0.55f));
    g.fillPath(dashedPath);

    const bool en = settings.isEnglish();
    g.setColour(settings.highlightColour);
    g.setFont(makeStudioFont(23.0f, true));
    g.drawText(tr(en, "拖放 .lrc / .yrc / .srt 歌词文件到此处", "Drop .lrc / .yrc / .srt / .txt Lyrics Here"),
               card.withTrimmedTop(42.0f).removeFromTop(36.0f),
               juce::Justification::centred,
               false);

    g.setColour(settings.unsungColour);
    g.setFont(makeStudioFont(14.0f, false));
    g.drawText(tr(en, "或按 Cmd+V 粘贴纯文本自动排版  ·  支持逐字高亮、无线投屏与独立副屏",
                      "Or press Cmd+V to smart-paste plain text  ·  Tap-to-Sync, iPad Cast & Booth Window"),
               card.withTrimmedTop(94.0f).removeFromTop(26.0f),
               juce::Justification::centred,
               true);

    g.setColour(settings.unsungColour.withAlpha(0.68f));
    g.setFont(makeStudioFont(12.5f, false));
    g.drawText(tr(en, "自动随 Studio One / Cubase 工程保存，零延迟音频无损直通",
                      "Recalls automatically with your DAW session · Zero-latency bit-accurate audio pass-through"),
               card.withTrimmedTop(140.0f).removeFromTop(24.0f),
               juce::Justification::centred,
               true);
}

void KaraokeView::paintBottomProgressAndHud(juce::Graphics& g, juce::Rectangle<float> bounds) const
{
    // 1. 底部 3px 极细卡拉OK播放进度条（对标 XM Lyrics Mate）
    const auto barRect = bounds.removeFromBottom(3.5f);
    g.setColour(settings.unsungColour.withAlpha(0.18f));
    g.fillRect(barRect);

    if (totalSongDurationSec > 0.1 && !singableIndices.empty())
    {
        const float ratio = static_cast<float>(std::clamp(renderCtx.effectiveTimeSec / totalSongDurationSec, 0.0, 1.0));
        g.setColour(settings.highlightColour);
        g.fillRect(barRect.withWidth(barRect.getWidth() * ratio));
    }

    // 2. 底部专业录音棚 HUD 信息条
    auto hudRect = bounds.removeFromBottom(28.0f).reduced(14.0f, 3.0f);

    const float dotSize = 8.0f;
    const auto dotCol = renderCtx.isRecording
        ? juce::Colour(0xFFEF4444)
        : (renderCtx.isPlaying ? juce::Colour(0xFF34D399) : juce::Colour(0xFF64748B));
    g.setColour(dotCol);
    g.fillEllipse(hudRect.getX(), hudRect.getCentreY() - dotSize * 0.5f, dotSize, dotSize);

    const bool en = settings.isEnglish();
    juce::String leftText;
    if (renderCtx.isRecording)
        leftText << tr(en, "录音中", "Recording");
    else if (renderCtx.hasHostSync)
        leftText << (renderCtx.isPlaying ? tr(en, "宿主播放中", "DAW Playing") : tr(en, "宿主已就绪", "DAW Ready"));
    else
        leftText << tr(en, "独立试播", "Standalone");

    if (renderCtx.hasBeatInfo)
    {
        const double ppqPerBeat = 4.0 / std::max(1, renderCtx.timeSigDen);
        const int beatInBar = std::clamp(
            static_cast<int>(std::floor((renderCtx.ppqPosition - renderCtx.ppqBarStart) / std::max(0.01, ppqPerBeat))) + 1,
            1,
            std::max(1, renderCtx.timeSigNum));
        leftText << "  ·  Bar " << renderCtx.barNumber << "." << beatInBar
                 << " (" << renderCtx.timeSigNum << "/" << renderCtx.timeSigDen << ")";
    }

    leftText << "  ·  " << juce::String(renderCtx.bpm, 1) << " BPM";
    if (!document.lines.empty() && !document.hasAnyTimedLine())
        leftText << tr(en, "  ·  手动翻句 (↑/↓)", "  ·  Manual Step (↑/↓)");

    g.setColour(settings.unsungColour.withAlpha(0.78f));
    g.setFont(makeStudioFont(12.0f, false));
    g.drawText(leftText, hudRect.withTrimmedLeft(16.0f), juce::Justification::centredLeft, false);

    juce::String rightText;
    if (std::abs(renderCtx.offsetMs) > 0.5f)
    {
        rightText << tr(en, "偏移 ", "Offset ")
                  << (renderCtx.offsetMs > 0.0f ? "+" : "")
                  << juce::String(static_cast<int>(std::round(renderCtx.offsetMs))) << "ms  ·  ";
    }
    rightText << LrcParser::formatTimestamp(renderCtx.effectiveTimeSec, false);
    if (totalSongDurationSec > 0.1)
        rightText << " / " << LrcParser::formatTimestamp(totalSongDurationSec, false);

    g.drawText(rightText, hudRect, juce::Justification::centredRight, false);
}

} // namespace studiolyric
