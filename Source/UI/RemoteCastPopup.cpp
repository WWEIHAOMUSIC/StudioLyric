#include "RemoteCastPopup.h"
#include "Model/Localization.h"
#include "UI/LookAndFeel.h"

namespace studiolyric
{

RemoteCastPopup::RemoteCastPopup(RemoteSyncServer& serverRef, bool en, std::function<void()> onStateChanged)
    : server(serverRef),
      isEnglish(en),
      onServerStateChanged(std::move(onStateChanged)),
      toggleServerBtn(tr(en, "开启局域网无线投屏", "Start Wireless Cast")),
      copyUrlBtn(tr(en, "复制地址", "Copy URL")),
      openBrowserBtn(tr(en, "本机预览", "Open Local"))
{
    setSize(324, 412);

    statusLabel.setFont(makeStudioFont(13.5f, true));
    statusLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(statusLabel);

    urlLabel.setFont(makeStudioFont(13.0f, false));
    urlLabel.setJustificationType(juce::Justification::centred);
    urlLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF7DD3FC));
    addAndMakeVisible(urlLabel);

    tipLabel.setText(
        tr(en,
           "手机 / iPad 与电脑连同一 Wi-Fi，扫码免装 App 即看 60fps 同步提词（关闭 DAW 插件窗口也不断连）",
           "Scan on any iPad / phone on the same Wi-Fi for a 60fps browser teleprompter (stays live even when plugin UI closes)"),
        juce::dontSendNotification);
    tipLabel.setFont(makeStudioFont(11.5f, false));
    tipLabel.setJustificationType(juce::Justification::centred);
    tipLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
    addAndMakeVisible(tipLabel);

    toggleServerBtn.onClick = [this] {
        if (server.isRunning())
            server.stopServer();
        else
            server.startServer(8765);

        refreshState();
        if (onServerStateChanged)
            onServerStateChanged();
    };
    addAndMakeVisible(toggleServerBtn);

    copyUrlBtn.onClick = [this] {
        if (currentUrl.isNotEmpty())
        {
            juce::SystemClipboard::copyTextToClipboard(currentUrl);
            copyUrlBtn.setButtonText(tr(isEnglish, "已复制!", "Copied!"));
        }
    };
    addAndMakeVisible(copyUrlBtn);

    openBrowserBtn.onClick = [this] {
        if (currentUrl.isNotEmpty())
            juce::URL(currentUrl).launchInDefaultBrowser();
    };
    addAndMakeVisible(openBrowserBtn);

    // 打开面板时若尚未启动服务，默认自动启动方便直接扫码
    if (!server.isRunning())
    {
        server.startServer(8765);
        if (onServerStateChanged)
            onServerStateChanged();
    }

    refreshState();
    startTimerHz(2);
}

RemoteCastPopup::~RemoteCastPopup()
{
    stopTimer();
}

void RemoteCastPopup::timerCallback()
{
    const int latestCount = server.getConnectedClientCount();
    if (latestCount != connectedClients)
        refreshState();
}

void RemoteCastPopup::refreshState()
{
    const bool isOn = server.isRunning();
    connectedClients = server.getConnectedClientCount();

    if (isOn)
    {
        const auto url = server.getLanUrl();
        if (url != currentUrl || !qrMatrix.isValid())
        {
            currentUrl = url;
            qrMatrix = QrCodeGenerator::encodeText(currentUrl.toStdString());
        }

        juce::String st = tr(isEnglish, "● 无线投屏运行中", "● Wireless Cast Live");
        if (connectedClients > 0)
        {
            if (isEnglish)
                st << "  ·  " << connectedClients << (connectedClients == 1 ? " device" : " devices");
            else
                st << juce::String::fromUTF8("  ·  已连 ") << connectedClients << juce::String::fromUTF8(" 台设备");
        }
        else
        {
            st << tr(isEnglish, "  ·  等待扫码", "  ·  Ready to scan");
        }

        statusLabel.setText(st, juce::dontSendNotification);
        statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF34D399));
        urlLabel.setText(currentUrl, juce::dontSendNotification);

        toggleServerBtn.setButtonText(tr(isEnglish, "停止投屏服务", "Stop Wireless Cast"));
        toggleServerBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF5B1E28));
        copyUrlBtn.setEnabled(true);
        openBrowserBtn.setEnabled(true);
    }
    else
    {
        currentUrl.clear();
        qrMatrix = {};
        statusLabel.setText(tr(isEnglish, "○ 局域网投屏已停止", "○ Wireless Cast Stopped"), juce::dontSendNotification);
        statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
        urlLabel.setText(tr(isEnglish, "点击下方按钮启动本地投屏", "Click below to start local LAN casting"), juce::dontSendNotification);

        toggleServerBtn.setButtonText(tr(isEnglish, "开启局域网无线投屏", "Start Wireless Cast"));
        toggleServerBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF0284C7));
        copyUrlBtn.setEnabled(false);
        openBrowserBtn.setEnabled(false);
    }

    repaint();
}

void RemoteCastPopup::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF131924));

    const auto qrCard = juce::Rectangle<float>(60.0f, 44.0f, 200.0f, 200.0f);
    g.setColour(juce::Colours::white);
    g.fillRoundedRectangle(qrCard, 12.0f);

    if (qrMatrix.isValid())
    {
        const int quietModules = 4;
        const int totalModules = qrMatrix.size + quietModules * 2;
        const float cell = qrCard.getWidth() / static_cast<float>(totalModules);

        g.setColour(juce::Colour(0xFF0B0F17));
        for (int r = 0; r < qrMatrix.size; ++r)
        {
            for (int c = 0; c < qrMatrix.size; ++c)
            {
                if (qrMatrix.get(r, c))
                {
                    const float x = qrCard.getX() + static_cast<float>(c + quietModules) * cell;
                    const float y = qrCard.getY() + static_cast<float>(r + quietModules) * cell;
                    g.fillRect(x, y, cell + 0.35f, cell + 0.35f);
                }
            }
        }
    }
    else
    {
        g.setColour(juce::Colour(0xFF64748B));
        g.setFont(makeStudioFont(14.0f, false));
        g.drawText(juce::String::fromUTF8("投屏未开启"), qrCard, juce::Justification::centred, false);
    }
}

void RemoteCastPopup::resized()
{
    auto area = getLocalBounds().reduced(16, 12);
    statusLabel.setBounds(area.removeFromTop(24));

    area.removeFromTop(216); // 为 200x200 二维码卡片留出空间

    urlLabel.setBounds(area.removeFromTop(22));
    area.removeFromTop(6);

    auto btnRow = area.removeFromTop(28);
    const int half = (btnRow.getWidth() - 8) / 2;
    copyUrlBtn.setBounds(btnRow.removeFromLeft(half));
    btnRow.removeFromLeft(8);
    openBrowserBtn.setBounds(btnRow);

    area.removeFromTop(8);
    toggleServerBtn.setBounds(area.removeFromTop(30));

    area.removeFromTop(8);
    tipLabel.setBounds(area);
}

} // namespace studiolyric
