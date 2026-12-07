#include "AboutSupportPopup.h"
#include "AppConfig.h"
#include "StudioLyricBinaryData.h"
#include "UI/LookAndFeel.h"

namespace studiolyric
{

AboutSupportPopup::AboutSupportPopup()
    : kofiBtn(juce::String::fromUTF8("☕ 赏一杯咖啡 (Ko-fi)")),
      githubBtn(juce::String::fromUTF8("GitHub / 检查更新")),
      copyWechatBtn(juce::String::fromUTF8("复制公众号名"))
{
    setSize(348, 432);

    wechatQrImage = juce::ImageFileFormat::loadFrom(
        StudioLyricBinaryData::wechat_mp_qr_jpeg,
        static_cast<size_t>(StudioLyricBinaryData::wechat_mp_qr_jpegSize));

    titleLabel.setText(
        juce::String(appinfo::kAppName) + "  v" + appinfo::kAppVersion,
        juce::dontSendNotification);
    titleLabel.setFont(makeStudioFont(17.0f, true));
    titleLabel.setJustificationType(juce::Justification::centred);
    titleLabel.setColour(juce::Label::textColourId, juce::Colour(0xFFF8FAFC));
    addAndMakeVisible(titleLabel);

    subtitleLabel.setText(
        juce::String::fromUTF8(appinfo::kBrandNameCn) + " (" + appinfo::kStudioNameEn + ")  ·  " + appinfo::kLicenseName,
        juce::dontSendNotification);
    subtitleLabel.setFont(makeStudioFont(11.5f, false));
    subtitleLabel.setJustificationType(juce::Justification::centred);
    subtitleLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
    addAndMakeVisible(subtitleLabel);

    wechatTitleLabel.setText(
        juce::String::fromUTF8("微信公众号：") + juce::String::fromUTF8(appinfo::kWeChatAccountName),
        juce::dontSendNotification);
    wechatTitleLabel.setFont(makeStudioFont(13.0f, true));
    wechatTitleLabel.setJustificationType(juce::Justification::centred);
    wechatTitleLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF7DD3FC));
    addAndMakeVisible(wechatTitleLabel);

    wechatTipLabel.setText(
        juce::String::fromUTF8(appinfo::kWeChatGuideText),
        juce::dontSendNotification);
    wechatTipLabel.setFont(makeStudioFont(11.5f, false));
    wechatTipLabel.setJustificationType(juce::Justification::centred);
    wechatTipLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
    addAndMakeVisible(wechatTipLabel);

    kofiBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFB45309));
    kofiBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFD97706));
    kofiBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    kofiBtn.setTooltip(juce::String::fromUTF8("前往 Ko-fi 请作者喝一杯咖啡，支持持续升级与 Windows 版开发"));
    kofiBtn.onClick = [] {
        juce::URL(appinfo::kKofiUrl).launchInDefaultBrowser();
    };
    addAndMakeVisible(kofiBtn);

    githubBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E293B));
    githubBtn.setTooltip(juce::String::fromUTF8("打开 GitHub 开源主页查看源码、提交建议或下载新版"));
    githubBtn.onClick = [] {
        juce::URL(appinfo::kGitHubReleasesUrl).launchInDefaultBrowser();
    };
    addAndMakeVisible(githubBtn);

    copyWechatBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E293B));
    copyWechatBtn.setTooltip(juce::String::fromUTF8("复制公众号名称，方便在微信中搜索关注"));
    copyWechatBtn.onClick = [this] {
        juce::SystemClipboard::copyTextToClipboard(juce::String::fromUTF8(appinfo::kWeChatAccountName));
        copyWechatBtn.setButtonText(juce::String::fromUTF8("已复制!"));
    };
    addAndMakeVisible(copyWechatBtn);
}

void AboutSupportPopup::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF131924));

    // 顶部品牌细分隔线
    g.setColour(juce::Colour(0xFF232C3C));
    g.drawHorizontalLine(60, 16.0f, static_cast<float>(getWidth() - 16));

    // 居中白色圆角卡片承载公众号二维码
    const auto qrCard = juce::Rectangle<float>(84.0f, 74.0f, 180.0f, 180.0f);
    g.setColour(juce::Colours::white);
    g.fillRoundedRectangle(qrCard, 12.0f);

    if (wechatQrImage.isValid())
    {
        const auto imgArea = qrCard.reduced(6.0f);
        g.drawImageWithin(wechatQrImage,
                          static_cast<int>(imgArea.getX()),
                          static_cast<int>(imgArea.getY()),
                          static_cast<int>(imgArea.getWidth()),
                          static_cast<int>(imgArea.getHeight()),
                          juce::RectanglePlacement::centred);
    }
    else
    {
        g.setColour(juce::Colour(0xFF475569));
        g.setFont(makeStudioFont(13.0f, true));
        g.drawText(juce::String::fromUTF8(appinfo::kWeChatAccountName),
                   qrCard,
                   juce::Justification::centred,
                   true);
    }
}

void AboutSupportPopup::resized()
{
    auto area = getLocalBounds().reduced(16, 12);

    titleLabel.setBounds(area.removeFromTop(24));
    subtitleLabel.setBounds(area.removeFromTop(18));

    // 跳过分隔线与二维码卡片区域（y = 60..260）
    area.removeFromTop(208);

    wechatTitleLabel.setBounds(area.removeFromTop(22));
    area.removeFromTop(2);
    wechatTipLabel.setBounds(area.removeFromTop(38));

    area.removeFromTop(8);
    kofiBtn.setBounds(area.removeFromTop(34));

    area.removeFromTop(8);
    auto row = area.removeFromTop(30);
    const int halfW = (row.getWidth() - 8) / 2;
    githubBtn.setBounds(row.removeFromLeft(halfW));
    row.removeFromLeft(8);
    copyWechatBtn.setBounds(row);
}

} // namespace studiolyric
