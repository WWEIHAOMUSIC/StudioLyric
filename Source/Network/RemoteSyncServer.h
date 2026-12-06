#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <map>
#include <memory>
#include "Model/LrcParser.h"
#include "Model/AppearanceSettings.h"
#include "UI/KaraokeView.h"

namespace studiolyric
{

// 零依赖跨平台局域网同步投屏服务器（基于 juce::StreamingSocket，支持 iPad/手机/电视浏览器 60fps 扫码零安装看词）
class RemoteSyncServer final : private juce::Thread
{
public:
    RemoteSyncServer();
    ~RemoteSyncServer() override;

    // 启动局域网 HTTP 投屏服务（优先绑定 preferredPort，被占用自动顺延）
    bool startServer(int preferredPort = 8765);
    void stopServer();

    bool isRunning() const noexcept { return running.load(std::memory_order_acquire); }
    int getPort() const noexcept { return activePort.load(std::memory_order_acquire); }
    juce::String getLanUrl() const;
    int getConnectedClientCount() const;

    // 由主窗 MessageThread 推送最新歌词、外观与实时播放快照（绝不触碰音频线程）
    void updateDocumentAndAppearance(const LrcDocument& doc, const AppearanceSettings& appearance);
    void updateLiveState(const KaraokeRenderContext& ctx);

    // 可选：绑定无锁宿主状态读取回调，确保即使关闭 DAW 插件窗口也能持续 60fps 同步
    void setHostContextProvider(std::function<bool(KaraokeRenderContext&)> provider);

    // 探测本机首选局域网 IPv4 地址（优先 Wi-Fi / 以太网私网地址）
    static juce::String detectBestLanIpAddress();

private:
    void run() override;
    void handleClientConnection(std::unique_ptr<juce::StreamingSocket> client);
    void sendHttpResponse(juce::StreamingSocket& client,
                          const char* statusLine,
                          const char* contentType,
                          const std::string& body) const;

    static std::string jsonEscape(const juce::String& s);
    static std::string buildLyricsPayloadJson(const LrcDocument& doc,
                                              const AppearanceSettings& app,
                                              uint64_t docRev);
    static const std::string& getMobileWebAppHtml();

    std::unique_ptr<juce::StreamingSocket> listenSocket;
    std::atomic<bool> running { false };
    std::atomic<int> activePort { 0 };

    juce::String cachedLanIp;

    mutable juce::CriticalSection payloadLock;
    std::string cachedStateJson;
    std::string cachedLyricsJson;
    uint64_t payloadRevision = 1;
    std::function<bool(KaraokeRenderContext&)> hostContextProvider;

    mutable juce::CriticalSection clientsLock;
    std::map<juce::String, double> activeClientsMs; // IP -> last seen hi-res ms

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RemoteSyncServer)
};

} // namespace studiolyric
