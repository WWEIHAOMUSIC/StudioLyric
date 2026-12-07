#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Network/QrCodeGenerator.h"
#include "Network/RemoteSyncServer.h"

namespace studiolyric
{

class RemoteCastPopup final : public juce::Component,
                              private juce::Timer
{
public:
    RemoteCastPopup(RemoteSyncServer& serverRef, bool isEnglish, std::function<void()> onStateChanged);
    ~RemoteCastPopup() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshState();

    RemoteSyncServer& server;
    bool isEnglish = false;
    std::function<void()> onServerStateChanged;

    QrMatrix qrMatrix;
    juce::String currentUrl;
    int connectedClients = 0;

    juce::TextButton toggleServerBtn;
    juce::TextButton copyUrlBtn;
    juce::TextButton openBrowserBtn;
    juce::Label statusLabel;
    juce::Label urlLabel;
    juce::Label tipLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RemoteCastPopup)
};

} // namespace studiolyric
