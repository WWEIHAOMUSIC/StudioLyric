#include "AboutSupportPopup.h"
#include "AppConfig.h"
#include "Model/Localization.h"
#include "StudioLyricBinaryData.h"
#include "UI/LookAndFeel.h"

namespace studiolyric
{

AboutSupportPopup::AboutSupportPopup(bool en)
    : isEnglish(en),
      afdianBtn(tr(en, "⚡ 爱发电支持", "⚡ Afdian (CN)")),
      kofiBtn(tr(en, "☕ Ko-fi 咖啡", "☕ Buy a Coffee")),
      githubBtn(tr(en, "GitHub / 检查更新", "GitHub / Updates")),
      copyWechatBtn(tr(en, "复制公众号名", "Copy WeChat ID"))
{
    setSize(364, 444);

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
        isEnglish
            ? (juce::String(appinfo::kStudioNameEn) + "  ·  " + appinfo::kLicenseName + " Open Source")
            : (juce::String::fromUTF8(appinfo::kBrandNameCn) + " (" + appinfo::kStudioNameEn + ")  ·  " + appinfo::kLicenseName),
        juce::dontSendNotification);
    subtitleLabel.setFont(makeStudioFont(11.5f, false));
    subtitleLabel.setJustificationType(juce::Justification::centred);
    subtitleLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
    addAndMakeVisible(subtitleLabel);

    wechatTitleLabel.setText(
        isEnglish
            ? (juce::String("WeChat Official Account: ") + juce::String::fromUTF8(appinfo::kWeChatAccountName))
            : (juce::String::fromUTF8("微信公众号：") + juce::String::fromUTF8(appinfo::kWeChatAccountName)),
        juce::dontSendNotification);
    wechatTitleLabel.setFont(makeStudioFont(13.0f, true));
    wechatTitleLabel.setJustificationType(juce::Justification::centred);
    wechatTitleLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF7DD3FC));
    addAndMakeVisible(wechatTitleLabel);

    wechatTipLabel.setText(
        isEnglish ? juce::String::fromUTF8(appinfo::kWeChatGuideTextEn)
                  : juce::String::fromUTF8(appinfo::kWeChatGuideTextZh),
        juce::dontSendNotification);
    wechatTipLabel.setFont(makeStudioFont(11.5f, false));
    wechatTipLabel.setJustificationType(juce::Justification::centred);
    wechatTipLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
    addAndMakeVisible(wechatTipLabel);

    afdianBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF6D28D9));
    afdianBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFF7C3AED));
    afdianBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    afdianBtn.setTooltip(tr(en, "前往爱发电支持作者，加速 Windows 版与持续升级",
                                "Support Weihao-music on Afdian (ifdian.net)"));
    afdianBtn.onClick = [] {
        juce::URL(appinfo::kAfdianUrl).launchInDefaultBrowser();
    };
    addAndMakeVisible(afdianBtn);

    kofiBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFB45309));
    kofiBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFD97706));
    kofiBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    kofiBtn.setTooltip(tr(en, "前往 Ko-fi 请作者喝一杯咖啡，支持持续开发",
                              "Buy Weihao-music a coffee on Ko-fi to fund Windows port & updates"));
    kofiBtn.onClick = [] {
        juce::URL(appinfo::kKofiUrl).launchInDefaultBrowser();
    };
    addAndMakeVisible(kofiBtn);

    githubBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E293B));
    githubBtn.setTooltip(tr(en, "打开 GitHub 开源主页查看源码、提交建议或下载新版",
                                "Open GitHub Releases to check for updates or report issues"));
    githubBtn.onClick = [] {
        juce::URL(appinfo::kGitHubReleasesUrl).launchInDefaultBrowser();
    };
    addAndMakeVisible(githubBtn);

    copyWechatBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E293B));
    copyWechatBtn.setTooltip(tr(en, "复制公众号名称，方便在微信中搜索关注",
                                    "Copy WeChat Official Account name to clipboard"));
    copyWechatBtn.onClick = [this] {
        juce::SystemClipboard::copyTextToClipboard(juce::String::fromUTF8(appinfo::kWeChatAccountName));
        copyWechatBtn.setButtonText(tr(isEnglish, "已复制!", "Copied!"));
    };
    addAndMakeVisible(copyWechatBtn);
}

void AboutSupportPopup::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF131924));

    g.setColour(juce::Colour(0xFF232C3C));
    g.drawHorizontalLine(60, 16.0f, static_cast<float>(getWidth() - 16));

    const auto qrCard = juce::Rectangle<float>((static_cast<float>(getWidth()) - 180.0f) * 0.5f, 74.0f, 180.0f, 180.0f);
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

    area.removeFromTop(208);

    wechatTitleLabel.setBounds(area.removeFromTop(22));
    area.removeFromTop(2);
    wechatTipLabel.setBounds(area.removeFromTop(40));

    area.removeFromTop(10);
    auto sponsorRow = area.removeFromTop(34);
    const int halfW = (sponsorRow.getWidth() - 8) / 2;
    if (isEnglish)
    {
        kofiBtn.setBounds(sponsorRow.removeFromLeft(halfW));
        sponsorRow.removeFromLeft(8);
        afdianBtn.setBounds(sponsorRow);
    }
    else
    {
        afdianBtn.setBounds(sponsorRow.removeFromLeft(halfW));
        sponsorRow.removeFromLeft(8);
        kofiBtn.setBounds(sponsorRow);
    }

    area.removeFromTop(8);
    auto row = area.removeFromTop(30);
    githubBtn.setBounds(row.removeFromLeft(halfW));
    row.removeFromLeft(8);
    copyWechatBtn.setBounds(row);
}

} // namespace studiolyric
