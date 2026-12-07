#include "AppearancePanel.h"
#include "LookAndFeel.h"

namespace studiolyric
{

namespace
{

class LiveColourSelector final : public juce::ColourSelector,
                                 private juce::ChangeListener
{
public:
    LiveColourSelector(juce::Colour initialColour, std::function<void(juce::Colour)> onPick)
        : juce::ColourSelector(showColourAtTop | showSliders | showColourspace),
          callback(std::move(onPick))
    {
        setCurrentColour(initialColour);
        setSize(280, 260);
        addChangeListener(this);
    }

    ~LiveColourSelector() override
    {
        removeChangeListener(this);
    }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override
    {
        if (callback)
            callback(getCurrentColour());
    }

    std::function<void(juce::Colour)> callback;
};

} // namespace

AppearancePanel::ColourSwatchButton::ColourSwatchButton(const juce::String& labelText, juce::Colour initialColour)
    : juce::TextButton(labelText), swatchColour(initialColour)
{
}

void AppearancePanel::ColourSwatchButton::setSwatchColour(juce::Colour c)
{
    swatchColour = c;
    repaint();
}

void AppearancePanel::ColourSwatchButton::paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    auto bg = juce::Colour(0xFF1A2230);
    if (isButtonDown)
        bg = bg.brighter(0.16f);
    else if (isMouseOver)
        bg = bg.brighter(0.08f);

    g.setColour(bg);
    g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(juce::Colour(0xFF334155));
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

    auto swatchRect = bounds.reduced(5.0f, 5.0f).removeFromLeft(16.0f);
    g.setColour(swatchColour);
    g.fillRoundedRectangle(swatchRect, 4.0f);
    g.setColour(juce::Colours::white.withAlpha(0.35f));
    g.drawRoundedRectangle(swatchRect, 4.0f, 1.0f);

    g.setColour(juce::Colour(0xFFE2E8F0));
    g.setFont(makeStudioFont(12.0f, false));
    g.drawText(getButtonText(),
               bounds.withTrimmedLeft(26.0f).withTrimmedRight(4.0f),
               juce::Justification::centredLeft,
               true);
}

AppearancePanel::AppearancePanel(std::function<void(const AppearanceSettings&)> onChange)
    : onSettingsChanged(std::move(onChange)),
      beatCountdownToggle(juce::String::fromUTF8("拍点倒数")),
      mirrorToggle(juce::String::fromUTF8("水平镜像")),
      langCycleBtn("中 / EN"),
      bgSolidBtn(juce::String::fromUTF8("纯色")),
      bgGradBtn(juce::String::fromUTF8("渐变")),
      bgImageBtn(juce::String::fromUTF8("图片")),
      pickImageBtn(juce::String::fromUTF8("选择背景图...")),
      bgColourButton(juce::String::fromUTF8("主底色"), settings.backgroundColour),
      bgSecondaryColourButton(juce::String::fromUTF8("渐变色"), settings.backgroundSecondaryColour),
      highlightColourButton(juce::String::fromUTF8("高亮字"), settings.highlightColour),
      unsungColourButton(juce::String::fromUTF8("未唱字"), settings.unsungColour),
      presetCyanBtn(juce::String::fromUTF8("星云青蓝")),
      presetGoldBtn(juce::String::fromUTF8("暗夜金光")),
      presetEmeraldBtn(juce::String::fromUTF8("舞台翡翠")),
      presetCrimsonBtn(juce::String::fromUTF8("演播红黑")),
      presetDaylightBtn(juce::String::fromUTF8("极简明棚"))
{
    fontSizeLabel.setText(juce::String::fromUTF8("字号"), juce::dontSendNotification);
    fontSizeLabel.setFont(makeStudioFont(12.0f, false));
    addAndMakeVisible(fontSizeLabel);

    fontSizeSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    fontSizeSlider.setRange(24.0, 96.0, 1.0);
    fontSizeSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
    fontSizeSlider.setTextValueSuffix("px");
    fontSizeSlider.onValueChange = [this] {
        if (suppressCallbacks)
            return;
        settings.fontSize = static_cast<float>(fontSizeSlider.getValue());
        notifyChanged();
    };
    addAndMakeVisible(fontSizeSlider);

    lineSpacingLabel.setText(juce::String::fromUTF8("行距"), juce::dontSendNotification);
    lineSpacingLabel.setFont(makeStudioFont(12.0f, false));
    addAndMakeVisible(lineSpacingLabel);

    lineSpacingSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    lineSpacingSlider.setRange(1.0, 2.4, 0.05);
    lineSpacingSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 46, 22);
    lineSpacingSlider.setTextValueSuffix("x");
    lineSpacingSlider.onValueChange = [this] {
        if (suppressCallbacks)
            return;
        settings.lineSpacing = static_cast<float>(lineSpacingSlider.getValue());
        notifyChanged();
    };
    addAndMakeVisible(lineSpacingSlider);

    beatCountdownToggle.onClick = [this] {
        if (suppressCallbacks)
            return;
        settings.showBeatCountdown = beatCountdownToggle.getToggleState();
        notifyChanged();
    };
    mirrorToggle.onClick = [this] {
        if (suppressCallbacks)
            return;
        settings.mirrorHorizontal = mirrorToggle.getToggleState();
        notifyChanged();
    };
    addAndMakeVisible(beatCountdownToggle);
    addAndMakeVisible(mirrorToggle);

    langCycleBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E293B));
    langCycleBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFF7DD3FC));
    langCycleBtn.onClick = [this] {
        settings.language = settings.isEnglish() ? AppLanguage::Chinese : AppLanguage::English;
        applyLocalizedText();
        notifyChanged();
    };
    addAndMakeVisible(langCycleBtn);

    bgModeLabel.setText(juce::String::fromUTF8("背景"), juce::dontSendNotification);
    bgModeLabel.setFont(makeStudioFont(12.0f, false));
    addAndMakeVisible(bgModeLabel);

    bgSolidBtn.onClick = [this] {
        settings.backgroundMode = BackgroundMode::Solid;
        updateBackgroundControlStates();
        notifyChanged();
    };
    bgGradBtn.onClick = [this] {
        settings.backgroundMode = BackgroundMode::Gradient;
        updateBackgroundControlStates();
        notifyChanged();
    };
    bgImageBtn.onClick = [this] {
        settings.backgroundMode = BackgroundMode::CustomImage;
        updateBackgroundControlStates();
        notifyChanged();
        if (settings.backgroundImagePath.isEmpty())
            openBackgroundImagePicker();
    };
    pickImageBtn.onClick = [this] { openBackgroundImagePicker(); };

    imageDimSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    imageDimSlider.setRange(0.15, 0.90, 0.05);
    imageDimSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    imageDimSlider.setTooltip(juce::String::fromUTF8("背景图压暗遮罩强度"));
    imageDimSlider.onValueChange = [this] {
        if (suppressCallbacks)
            return;
        settings.backgroundDimAmount = static_cast<float>(imageDimSlider.getValue());
        notifyChanged();
    };

    addAndMakeVisible(bgSolidBtn);
    addAndMakeVisible(bgGradBtn);
    addAndMakeVisible(bgImageBtn);
    addAndMakeVisible(pickImageBtn);
    addAndMakeVisible(imageDimSlider);

    bgColourButton.onClick = [this] {
        openColourPicker(bgColourButton, [this](juce::Colour c) {
            settings.backgroundColour = c;
            bgColourButton.setSwatchColour(c);
            notifyChanged();
        });
    };
    bgSecondaryColourButton.onClick = [this] {
        openColourPicker(bgSecondaryColourButton, [this](juce::Colour c) {
            settings.backgroundSecondaryColour = c;
            bgSecondaryColourButton.setSwatchColour(c);
            notifyChanged();
        });
    };
    highlightColourButton.onClick = [this] {
        openColourPicker(highlightColourButton, [this](juce::Colour c) {
            settings.highlightColour = c;
            highlightColourButton.setSwatchColour(c);
            notifyChanged();
        });
    };
    unsungColourButton.onClick = [this] {
        openColourPicker(unsungColourButton, [this](juce::Colour c) {
            settings.unsungColour = c;
            unsungColourButton.setSwatchColour(c);
            notifyChanged();
        });
    };

    addAndMakeVisible(bgColourButton);
    addAndMakeVisible(bgSecondaryColourButton);
    addAndMakeVisible(highlightColourButton);
    addAndMakeVisible(unsungColourButton);

    presetLabel.setText(juce::String::fromUTF8("预设主题:"), juce::dontSendNotification);
    presetLabel.setFont(makeStudioFont(12.0f, false));
    addAndMakeVisible(presetLabel);

    auto applyPreset = [this](const AppearanceSettings& preset) {
        settings.backgroundMode = preset.backgroundMode;
        settings.backgroundColour = preset.backgroundColour;
        settings.backgroundSecondaryColour = preset.backgroundSecondaryColour;
        settings.highlightColour = preset.highlightColour;
        settings.unsungColour = preset.unsungColour;
        setSettings(settings);
        notifyChanged();
    };

    presetCyanBtn.onClick = [applyPreset] { applyPreset(AppearanceSettings::presetNebulaCyan()); };
    presetGoldBtn.onClick = [applyPreset] { applyPreset(AppearanceSettings::presetGoldenStudio()); };
    presetEmeraldBtn.onClick = [applyPreset] { applyPreset(AppearanceSettings::presetEmeraldStage()); };
    presetCrimsonBtn.onClick = [applyPreset] { applyPreset(AppearanceSettings::presetCrimsonBooth()); };
    presetDaylightBtn.onClick = [applyPreset] { applyPreset(AppearanceSettings::presetBrightDaylight()); };

    addAndMakeVisible(presetCyanBtn);
    addAndMakeVisible(presetGoldBtn);
    addAndMakeVisible(presetEmeraldBtn);
    addAndMakeVisible(presetCrimsonBtn);
    addAndMakeVisible(presetDaylightBtn);

    setSettings(settings);
}

void AppearancePanel::setSettings(const AppearanceSettings& newSettings)
{
    suppressCallbacks = true;
    settings = newSettings;
    fontSizeSlider.setValue(settings.fontSize, juce::dontSendNotification);
    lineSpacingSlider.setValue(settings.lineSpacing, juce::dontSendNotification);
    imageDimSlider.setValue(settings.backgroundDimAmount, juce::dontSendNotification);
    beatCountdownToggle.setToggleState(settings.showBeatCountdown, juce::dontSendNotification);
    mirrorToggle.setToggleState(settings.mirrorHorizontal, juce::dontSendNotification);

    bgColourButton.setSwatchColour(settings.backgroundColour);
    bgSecondaryColourButton.setSwatchColour(settings.backgroundSecondaryColour);
    highlightColourButton.setSwatchColour(settings.highlightColour);
    unsungColourButton.setSwatchColour(settings.unsungColour);
    applyLocalizedText();
    updateBackgroundControlStates();
    suppressCallbacks = false;
}

void AppearancePanel::applyLocalizedText()
{
    const bool en = settings.isEnglish();
    fontSizeLabel.setText(tr(en, "字号", "Size"), juce::dontSendNotification);
    lineSpacingLabel.setText(tr(en, "行距", "Gap"), juce::dontSendNotification);
    beatCountdownToggle.setButtonText(tr(en, "拍点倒数", "Beat Cue"));
    mirrorToggle.setButtonText(tr(en, "水平镜像", "Mirror"));
    langCycleBtn.setButtonText(en ? juce::String::fromUTF8("中文") : juce::String("EN"));
    langCycleBtn.setTooltip(tr(en, "切换软件界面语言（中文 / English）", "Switch UI Language (English / 简体中文)"));

    bgModeLabel.setText(tr(en, "背景", "BG"), juce::dontSendNotification);
    bgSolidBtn.setButtonText(tr(en, "纯色", "Solid"));
    bgGradBtn.setButtonText(tr(en, "渐变", "Grad"));
    bgImageBtn.setButtonText(tr(en, "图片", "Image"));
    pickImageBtn.setButtonText(tr(en, "选择背景图...", "Pick Image..."));
    imageDimSlider.setTooltip(tr(en, "背景图压暗遮罩强度", "Background image dim overlay strength"));

    bgColourButton.setButtonText(tr(en, "主底色", "Base"));
    bgSecondaryColourButton.setButtonText(tr(en, "渐变色", "Glow"));
    highlightColourButton.setButtonText(tr(en, "高亮字", "Active"));
    unsungColourButton.setButtonText(tr(en, "未唱字", "Idle"));

    presetLabel.setText(tr(en, "预设主题:", "Presets:"), juce::dontSendNotification);
    presetCyanBtn.setButtonText(tr(en, "星云青蓝", "Nebula"));
    presetGoldBtn.setButtonText(tr(en, "暗夜金光", "Gold"));
    presetEmeraldBtn.setButtonText(tr(en, "舞台翡翠", "Emerald"));
    presetCrimsonBtn.setButtonText(tr(en, "演播红黑", "Crimson"));
    presetDaylightBtn.setButtonText(tr(en, "极简明棚", "Daylight"));
}

void AppearancePanel::updateBackgroundControlStates()
{
    bgSolidBtn.setToggleState(settings.backgroundMode == BackgroundMode::Solid, juce::dontSendNotification);
    bgGradBtn.setToggleState(settings.backgroundMode == BackgroundMode::Gradient, juce::dontSendNotification);
    bgImageBtn.setToggleState(settings.backgroundMode == BackgroundMode::CustomImage, juce::dontSendNotification);

    const bool isImg = (settings.backgroundMode == BackgroundMode::CustomImage);
    pickImageBtn.setVisible(isImg);
    imageDimSlider.setVisible(isImg);
    bgSecondaryColourButton.setVisible(settings.backgroundMode == BackgroundMode::Gradient);
    resized();
}

void AppearancePanel::openColourPicker(ColourSwatchButton& button, std::function<void(juce::Colour)> applyColour)
{
    auto selector = std::make_unique<LiveColourSelector>(button.getSwatchColour(), std::move(applyColour));
    juce::CallOutBox::launchAsynchronously(std::move(selector), button.getScreenBounds(), nullptr);
}

void AppearancePanel::openBackgroundImagePicker()
{
    imageChooser = std::make_unique<juce::FileChooser>(
        tr(settings.isEnglish(), "选择自定义背景图片", "Choose Custom Background Image"),
        juce::File::getSpecialLocation(juce::File::userPicturesDirectory),
        "*.png;*.jpg;*.jpeg;*.webp");

    constexpr auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    imageChooser->launchAsync(flags, [this](const juce::FileChooser& chooser) {
        const auto file = chooser.getResult();
        if (!file.existsAsFile())
            return;

        settings.backgroundMode = BackgroundMode::CustomImage;
        settings.backgroundImagePath = file.getFullPathName();
        updateBackgroundControlStates();
        notifyChanged();
    });
}

void AppearancePanel::notifyChanged()
{
    if (onSettingsChanged)
        onSettingsChanged(settings);
}

void AppearancePanel::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF131822));
    g.setColour(juce::Colour(0xFF253041));
    g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
}

void AppearancePanel::resized()
{
    auto area = getLocalBounds().reduced(14, 8);

    // 第一行：字号 + 行距 + 拍点倒数 + 水平镜像 + 语言切换
    auto row1 = area.removeFromTop(26);
    langCycleBtn.setBounds(row1.removeFromRight(46));
    row1.removeFromRight(8);
    mirrorToggle.setBounds(row1.removeFromRight(86));
    row1.removeFromRight(6);
    beatCountdownToggle.setBounds(row1.removeFromRight(90));
    row1.removeFromRight(10);

    const int halfSliderW = std::max(140, (row1.getWidth() - 14) / 2);
    auto fsArea = row1.removeFromLeft(halfSliderW);
    fontSizeLabel.setBounds(fsArea.removeFromLeft(36));
    fontSizeSlider.setBounds(fsArea);

    row1.removeFromLeft(14);
    lineSpacingLabel.setBounds(row1.removeFromLeft(36));
    lineSpacingSlider.setBounds(row1);

    area.removeFromTop(7);

    // 第二行：背景模式 + 选图/遮罩 + 四色选择器
    auto row2 = area.removeFromTop(26);
    bgModeLabel.setBounds(row2.removeFromLeft(36));
    bgSolidBtn.setBounds(row2.removeFromLeft(48));
    row2.removeFromLeft(4);
    bgGradBtn.setBounds(row2.removeFromLeft(48));
    row2.removeFromLeft(4);
    bgImageBtn.setBounds(row2.removeFromLeft(48));
    row2.removeFromLeft(8);

    if (settings.backgroundMode == BackgroundMode::CustomImage)
    {
        pickImageBtn.setBounds(row2.removeFromLeft(94));
        row2.removeFromLeft(6);
        imageDimSlider.setBounds(row2.removeFromLeft(92));
        row2.removeFromLeft(8);
    }

    unsungColourButton.setBounds(row2.removeFromRight(82));
    row2.removeFromRight(6);
    highlightColourButton.setBounds(row2.removeFromRight(82));
    row2.removeFromRight(6);
    if (settings.backgroundMode == BackgroundMode::Gradient)
    {
        bgSecondaryColourButton.setBounds(row2.removeFromRight(82));
        row2.removeFromRight(6);
    }
    bgColourButton.setBounds(row2.removeFromRight(82));

    area.removeFromTop(7);

    // 第三行：5 套精选主题预设
    auto row3 = area.removeFromTop(26);
    presetLabel.setBounds(row3.removeFromLeft(64));
    const int gap = 6;
    const int btnW = std::min(96, std::max(64, (row3.getWidth() - gap * 4) / 5));

    presetCyanBtn.setBounds(row3.removeFromLeft(btnW));
    row3.removeFromLeft(gap);
    presetGoldBtn.setBounds(row3.removeFromLeft(btnW));
    row3.removeFromLeft(gap);
    presetEmeraldBtn.setBounds(row3.removeFromLeft(btnW));
    row3.removeFromLeft(gap);
    presetCrimsonBtn.setBounds(row3.removeFromLeft(btnW));
    row3.removeFromLeft(gap);
    presetDaylightBtn.setBounds(row3.removeFromLeft(btnW));
}

} // namespace studiolyric
