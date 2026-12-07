#include "RemoteSyncServer.h"
#include "UI/LookAndFeel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <sstream>

#if JUCE_MAC || JUCE_LINUX
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#endif

namespace studiolyric
{

namespace
{

std::string colourToHexCss(juce::Colour c)
{
    std::ostringstream oss;
    oss << "#" << std::hex << std::setfill('0')
        << std::setw(2) << static_cast<int>(c.getRed())
        << std::setw(2) << static_cast<int>(c.getGreen())
        << std::setw(2) << static_cast<int>(c.getBlue());
    return oss.str();
}

} // namespace

RemoteSyncServer::RemoteSyncServer()
    : juce::Thread("StudioLyricRemoteSyncServer")
{
    cachedStateJson = R"({"t":0,"playing":false,"rec":false,"bpm":120,"bar":1,"beat":1,"sigNum":4,"sigDen":4,"offsetMs":0,"rev":1})";
    cachedLyricsJson = R"({"rev":1,"title":"","artist":"","lines":[],"appearance":{}})";
}

RemoteSyncServer::~RemoteSyncServer()
{
    stopServer();
}

juce::String RemoteSyncServer::detectBestLanIpAddress()
{
#if JUCE_MAC || JUCE_LINUX
    struct ifaddrs* ifAddrList = nullptr;
    if (getifaddrs(&ifAddrList) == 0 && ifAddrList != nullptr)
    {
        juce::String preferredEnIp;
        juce::String fallbackPrivateIp;
        juce::String anyNonLoopbackIp;

        for (auto* ifa = ifAddrList; ifa != nullptr; ifa = ifa->ifa_next)
        {
            if (ifa->ifa_addr == nullptr || ifa->ifa_addr->sa_family != AF_INET)
                continue;
            if ((ifa->ifa_flags & IFF_UP) == 0 || (ifa->ifa_flags & IFF_LOOPBACK) != 0)
                continue;

            char addrBuf[INET_ADDRSTRLEN] {};
            auto* sin = reinterpret_cast<struct sockaddr_in*>(ifa->ifa_addr);
            if (inet_ntop(AF_INET, &sin->sin_addr, addrBuf, sizeof(addrBuf)) == nullptr)
                continue;

            const juce::String ip(addrBuf);
            const juce::String name(ifa->ifa_name != nullptr ? ifa->ifa_name : "");

            // 忽略 link-local (169.254.x.x)
            if (ip.startsWith("169.254."))
                continue;

            const bool isPrivate = ip.startsWith("192.168.") || ip.startsWith("10.") || ip.startsWith("172.");
            if (isPrivate && (name == "en0" || name == "en1" || name.startsWith("en")))
            {
                if (preferredEnIp.isEmpty())
                    preferredEnIp = ip;
            }
            else if (isPrivate && fallbackPrivateIp.isEmpty())
            {
                fallbackPrivateIp = ip;
            }
            else if (anyNonLoopbackIp.isEmpty())
            {
                anyNonLoopbackIp = ip;
            }
        }

        freeifaddrs(ifAddrList);

        if (preferredEnIp.isNotEmpty())
            return preferredEnIp;
        if (fallbackPrivateIp.isNotEmpty())
            return fallbackPrivateIp;
        if (anyNonLoopbackIp.isNotEmpty())
            return anyNonLoopbackIp;
    }
#endif

    const auto addrs = juce::IPAddress::getAllAddresses(false);
    juce::String fallbackPublicIp;
    for (const auto& a : addrs)
    {
        const auto s = a.toString();
        if (a == juce::IPAddress::local() || s.startsWith("127.") || s.startsWith("169.254.") || !s.containsChar('.'))
            continue;
        if (s.startsWith("192.168.") || s.startsWith("10.") || s.startsWith("172."))
            return s;
        if (fallbackPublicIp.isEmpty())
            fallbackPublicIp = s;
    }

    if (fallbackPublicIp.isNotEmpty())
        return fallbackPublicIp;

    return "127.0.0.1";
}

bool RemoteSyncServer::startServer(int preferredPort)
{
    if (running.load(std::memory_order_acquire))
        return true;

    cachedLanIp = detectBestLanIpAddress();

    for (int p = preferredPort; p < preferredPort + 16; ++p)
    {
        auto sock = std::make_unique<juce::StreamingSocket>();
        if (sock->createListener(p, ""))
        {
            listenSocket = std::move(sock);
            activePort.store(p, std::memory_order_release);
            running.store(true, std::memory_order_release);
            startThread();
            return true;
        }
    }

    return false;
}

void RemoteSyncServer::stopServer()
{
    running.store(false, std::memory_order_release);
    signalThreadShouldExit();

    if (listenSocket != nullptr)
        listenSocket->close();

    stopThread(1500);
    listenSocket.reset();
    activePort.store(0, std::memory_order_release);

    const juce::ScopedLock lock(clientsLock);
    activeClientsMs.clear();
}

juce::String RemoteSyncServer::getLanUrl() const
{
    const int p = activePort.load(std::memory_order_acquire);
    if (p <= 0)
        return {};
    const auto ip = cachedLanIp.isNotEmpty() ? cachedLanIp : detectBestLanIpAddress();
    return "http://" + ip + ":" + juce::String(p);
}

int RemoteSyncServer::getConnectedClientCount() const
{
    const double cutoff = juce::Time::getMillisecondCounterHiRes() - 5000.0;
    const juce::ScopedLock lock(clientsLock);
    int count = 0;
    for (const auto& kv : activeClientsMs)
    {
        if (kv.second >= cutoff)
            ++count;
    }
    return count;
}

void RemoteSyncServer::updateDocumentAndAppearance(const LrcDocument& doc, const AppearanceSettings& appearance)
{
    const juce::ScopedLock lock(payloadLock);
    ++payloadRevision;
    cachedLyricsJson = buildLyricsPayloadJson(doc, appearance, payloadRevision);
}

void RemoteSyncServer::setHostContextProvider(std::function<bool(KaraokeRenderContext&)> provider)
{
    const juce::ScopedLock lock(payloadLock);
    hostContextProvider = std::move(provider);
}

void RemoteSyncServer::updateLiveState(const KaraokeRenderContext& ctx)
{
    const double ppqPerBeat = 4.0 / std::max(1, ctx.timeSigDen);
    const int beatInBar = ctx.hasBeatInfo
        ? std::clamp(static_cast<int>(std::floor((ctx.ppqPosition - ctx.ppqBarStart) / std::max(0.01, ppqPerBeat))) + 1,
                     1, std::max(1, ctx.timeSigNum))
        : 1;

    uint64_t revSnapshot = 1;
    {
        const juce::ScopedLock lock(payloadLock);
        revSnapshot = payloadRevision;
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3)
        << "{\"t\":" << ctx.effectiveTimeSec
        << ",\"playing\":" << (ctx.isPlaying ? "true" : "false")
        << ",\"rec\":" << (ctx.isRecording ? "true" : "false")
        << ",\"host\":" << (ctx.hasHostSync ? "true" : "false")
        << ",\"hasBeat\":" << (ctx.hasBeatInfo ? "true" : "false")
        << ",\"bpm\":" << std::setprecision(2) << ctx.bpm
        << ",\"bar\":" << ctx.barNumber
        << ",\"beat\":" << beatInBar
        << ",\"sigNum\":" << ctx.timeSigNum
        << ",\"sigDen\":" << ctx.timeSigDen
        << ",\"offsetMs\":" << static_cast<int>(std::round(ctx.offsetMs))
        << ",\"manualIdx\":" << ctx.manualSingableIndex
        << ",\"lang\":\"" << (ctx.isEnglish ? "en" : "zh") << "\""
        << ",\"rev\":" << revSnapshot
        << "}";

    const juce::ScopedLock lock(payloadLock);
    cachedStateJson = oss.str();
}

void RemoteSyncServer::run()
{
    while (!threadShouldExit() && running.load(std::memory_order_acquire))
    {
        if (listenSocket == nullptr)
            break;

        const int ready = listenSocket->waitUntilReady(true, 150);
        if (ready < 0)
            break;
        if (ready == 0)
            continue;

        std::unique_ptr<juce::StreamingSocket> client(listenSocket->waitForNextConnection());
        if (client != nullptr)
            handleClientConnection(std::move(client));
    }
}

void RemoteSyncServer::handleClientConnection(std::unique_ptr<juce::StreamingSocket> client)
{
    if (client == nullptr)
        return;

    if (client->waitUntilReady(true, 400) <= 0)
    {
        client->close();
        return;
    }

    char reqBuf[2048] {};
    const int bytesRead = client->read(reqBuf, sizeof(reqBuf) - 1, false);
    if (bytesRead <= 0)
    {
        client->close();
        return;
    }

    const std::string request(reqBuf, static_cast<size_t>(bytesRead));
    const size_t lineEnd = request.find("\r\n");
    const std::string firstLine = (lineEnd != std::string::npos) ? request.substr(0, lineEnd) : request;

    std::string path = "/";
    const size_t sp1 = firstLine.find(' ');
    if (sp1 != std::string::npos)
    {
        const size_t sp2 = firstLine.find(' ', sp1 + 1);
        if (sp2 != std::string::npos && sp2 > sp1 + 1)
            path = firstLine.substr(sp1 + 1, sp2 - sp1 - 1);
    }

    // 剥离查询参数
    const size_t qPos = path.find('?');
    if (qPos != std::string::npos)
        path = path.substr(0, qPos);

    // 记录局域网活跃设备
    {
        const auto hostKey = client->getHostName().isNotEmpty() ? client->getHostName() : juce::String("client");
        const double nowMs = juce::Time::getMillisecondCounterHiRes();
        const juce::ScopedLock lock(clientsLock);
        activeClientsMs[hostKey] = nowMs;
    }

    if (path == "/api/state")
    {
        // 若宿主处于活跃同步态，直接无锁采集最新 DAW 位置，保证关窗也不断连
        std::function<bool(KaraokeRenderContext&)> providerCopy;
        {
            const juce::ScopedLock lock(payloadLock);
            providerCopy = hostContextProvider;
        }
        if (providerCopy)
        {
            KaraokeRenderContext hostCtx;
            if (providerCopy(hostCtx))
                updateLiveState(hostCtx);
        }

        std::string body;
        {
            const juce::ScopedLock lock(payloadLock);
            body = cachedStateJson;
        }
        sendHttpResponse(*client, "HTTP/1.1 200 OK", "application/json; charset=utf-8", body);
    }
    else if (path == "/api/lyrics")
    {
        std::string body;
        {
            const juce::ScopedLock lock(payloadLock);
            body = cachedLyricsJson;
        }
        sendHttpResponse(*client, "HTTP/1.1 200 OK", "application/json; charset=utf-8", body);
    }
    else if (path == "/" || path == "/index.html")
    {
        sendHttpResponse(*client, "HTTP/1.1 200 OK", "text/html; charset=utf-8", getMobileWebAppHtml());
    }
    else
    {
        sendHttpResponse(*client, "HTTP/1.1 404 Not Found", "text/plain; charset=utf-8", "Not Found");
    }

    client->close();
}

void RemoteSyncServer::sendHttpResponse(juce::StreamingSocket& client,
                                        const char* statusLine,
                                        const char* contentType,
                                        const std::string& body) const
{
    std::ostringstream hdr;
    hdr << statusLine << "\r\n"
        << "Content-Type: " << contentType << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Cache-Control: no-store, no-cache, must-revalidate\r\n"
        << "Access-Control-Allow-Origin: *\r\n"
        << "Connection: close\r\n\r\n";

    const std::string headerStr = hdr.str();
    client.write(headerStr.data(), static_cast<int>(headerStr.size()));

    size_t sent = 0;
    while (sent < body.size())
    {
        const int chunk = static_cast<int>(std::min<size_t>(16384, body.size() - sent));
        const int n = client.write(body.data() + sent, chunk);
        if (n <= 0)
            break;
        sent += static_cast<size_t>(n);
    }
}

std::string RemoteSyncServer::jsonEscape(const juce::String& s)
{
    const auto utf8 = s.toStdString();
    std::string out;
    out.reserve(utf8.size() + 8);
    for (char rawCh : utf8)
    {
        const auto c = static_cast<unsigned char>(rawCh);
        switch (c)
        {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20)
                {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                }
                else
                {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

std::string RemoteSyncServer::buildLyricsPayloadJson(const LrcDocument& doc,
                                                     const AppearanceSettings& app,
                                                     uint64_t docRev)
{
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3);
    oss << "{\"rev\":" << docRev
        << ",\"title\":\"" << jsonEscape(doc.metadata.title.isNotEmpty() ? doc.metadata.title : doc.sourceFileName) << "\""
        << ",\"artist\":\"" << jsonEscape(doc.metadata.artist) << "\""
        << ",\"format\":\"" << jsonEscape(doc.detectedFormat) << "\""
        << ",\"appearance\":{"
        << "\"fontSize\":" << static_cast<int>(std::round(app.fontSize))
        << ",\"lineSpacing\":" << app.lineSpacing
        << ",\"bg\":\"" << colourToHexCss(app.backgroundColour) << "\""
        << ",\"bg2\":\"" << colourToHexCss(app.backgroundSecondaryColour) << "\""
        << ",\"bgMode\":" << static_cast<int>(app.backgroundMode)
        << ",\"highlight\":\"" << colourToHexCss(app.highlightColour) << "\""
        << ",\"unsung\":\"" << colourToHexCss(app.unsungColour) << "\""
        << ",\"layout\":" << static_cast<int>(app.layoutMode)
        << ",\"hlMode\":" << static_cast<int>(app.highlightMode)
        << ",\"mirror\":" << (app.mirrorHorizontal ? "true" : "false")
        << ",\"beatCount\":" << (app.showBeatCountdown ? "true" : "false")
        << ",\"light\":" << (app.isLightTheme() ? "true" : "false")
        << ",\"lang\":\"" << (app.isEnglish() ? "en" : "zh") << "\""
        << "},\"lines\":[";

    bool firstLine = true;
    for (const auto& l : doc.lines)
    {
        if (!firstLine)
            oss << ",";
        firstLine = false;

        oss << "{\"t\":" << (l.hasTimestamp ? l.timeSeconds : -1.0)
            << ",\"timed\":" << (l.hasTimestamp ? "true" : "false")
            << ",\"end\":" << l.endSeconds
            << ",\"text\":\"" << jsonEscape(l.text) << "\""
            << ",\"sec\":\"" << jsonEscape(l.section) << "\""
            << ",\"grp\":" << static_cast<int>(l.group)
            << ",\"grpName\":\"" << jsonEscape(singerGroupLabel(l.group, app.isEnglish())) << "\""
            << ",\"grpColor\":\"" << colourToHexCss(singerGroupColour(l.group, app.highlightColour)) << "\""
            << ",\"note\":\"" << jsonEscape(l.vocalNote) << "\""
            << ",\"words\":[";

        for (size_t wi = 0; wi < l.words.size(); ++wi)
        {
            if (wi > 0)
                oss << ",";
            const auto& w = l.words[wi];
            oss << "{\"s\":" << w.startSeconds
                << ",\"e\":" << w.endSeconds
                << ",\"w\":\"" << jsonEscape(w.text) << "\"}";
        }
        oss << "]}";
    }
    oss << "]}";
    return oss.str();
}

const std::string& RemoteSyncServer::getMobileWebAppHtml()
{
    static const std::string html = std::string(R"HTML(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<title>StudioLyric · 无线提词屏</title>
<style>
:root{--bg:#090b10;--bg2:#132033;--hl:#38bdf8;--unsung:#94a3b8;--active-base:#f8fafc;--font:52px;--spacing:1.5}
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent;user-select:none}
html,body{width:100%;height:100%;overflow:hidden;font-family:-apple-system,"PingFang SC","Hiragino Sans GB","Microsoft YaHei",sans-serif;background:radial-gradient(circle at 50% 42%,var(--bg2),var(--bg) 78%);color:var(--unsung)}
#stage{position:relative;width:100%;height:100%;display:flex;flex-direction:column;justify-content:center;align-items:center;padding:64px 5vw 46px;transition:transform .2s ease}
#stage.mirror{transform:scaleX(-1)}
#recRing{position:fixed;inset:0;pointer-events:none;border:3px solid transparent;transition:opacity .2s;opacity:0;z-index:20}
#recRing.on{opacity:1;border-color:rgba(239,68,68,.9);box-shadow:inset 0 0 28px rgba(239,68,68,.38);animation:recPulse 1.3s ease-in-out infinite}
@keyframes recPulse{0%,100%{opacity:.55}50%{opacity:1}}
#recBadge{position:fixed;top:14px;left:16px;z-index:25;display:none;align-items:center;gap:8px;padding:6px 14px;border-radius:999px;background:rgba(127,29,29,.88);border:1.5px solid #ef4444;color:#fff;font-weight:700;font-size:13px;letter-spacing:.6px}
#recBadge.on{display:flex}
#recDot{width:8px;height:8px;border-radius:50%;background:#f87171}
#songHeader{position:fixed;top:14px;left:50%;transform:translateX(-50%);font-size:13px;color:var(--unsung);opacity:.62;white-space:nowrap;max-width:65vw;overflow:hidden;text-overflow:ellipsis;z-index:10}
#cueBox{position:fixed;top:46px;left:50%;transform:translateX(-50%);display:none;flex-direction:column;align-items:center;gap:8px;padding:10px 24px;border-radius:16px;background:rgba(15,23,42,.86);border:1.5px solid var(--hl);z-index:15;min-width:240px}
#cueBox.on{display:flex}
#cueText{font-size:14px;font-weight:700;color:var(--hl)}
#cueDots{display:flex;gap:14px;align-items:center;height:18px}
.dot{width:12px;height:12px;border-radius:50%;background:rgba(148,163,184,.28);transition:transform .12s,background .12s}
.dot.lit{background:var(--hl);box-shadow:0 0 12px var(--hl)}
.dot.down.lit{background:#ffd166;box-shadow:0 0 14px #ffd166;transform:scale(1.22)}
#linesWrap{width:100%;max-width:1200px;display:flex;flex-direction:column;align-items:center;gap:calc(var(--font) * 0.42)}
.lineRow{width:100%;display:flex;flex-direction:column;align-items:center;text-align:center;transition:opacity .22s ease,transform .22s ease}
.lineRow.prev{opacity:.34;transform:scale(.56)}
.lineRow.next1{opacity:.58;transform:scale(.64)}
.lineRow.next2{opacity:.30;transform:scale(.50)}
.lineRow.hero{opacity:1;transform:scale(1.18);padding:10px 24px;border-radius:16px;background:rgba(56,189,248,.09);position:relative}
.badges{display:flex;gap:8px;margin-bottom:6px;flex-wrap:wrap;justify-content:center}
.pill{font-size:12px;font-weight:700;padding:2px 10px;border-radius:999px;border:1px solid currentColor;background:rgba(255,255,255,.06)}
.heroInner{display:inline-flex;align-items:center;justify-content:center;gap:14px;max-width:96%}
.accentBar{width:5px;min-height:36px;height:0.85em;border-radius:3px;background:var(--hl);box-shadow:0 0 12px var(--hl);flex-shrink:0}
.karaokeText{position:relative;display:inline-block;font-size:var(--font);font-weight:800;line-height:1.35;white-space:nowrap}
.baseLayer{color:var(--active-base)}
.sweepLayer{position:absolute;left:0;top:0;white-space:nowrap;overflow:hidden;color:var(--hl);text-shadow:0 0 18px rgba(56,189,248,.38);pointer-events:none}
.subText{font-size:var(--font);font-weight:600;line-height:1.35;color:var(--unsung)}
.breath{color:#fb923c;font-weight:800}
#emptyTip{font-size:20px;color:var(--unsung);text-align:center;line-height:1.8;opacity:.8}
#progressTrack{position:fixed;left:0;right:0;bottom:0;height:4px;background:rgba(148,163,184,.18)}
#progressFill{height:100%;width:0;background:var(--hl)}
#hud{position:fixed;left:16px;right:16px;bottom:10px;display:flex;justify-content:space-between;font-size:12px;color:var(--unsung);opacity:.72;pointer-events:none}
#ctrlBar{position:fixed;bottom:34px;left:50%;transform:translateX(-50%);display:flex;gap:8px;padding:8px 12px;border-radius:999px;background:rgba(15,23,42,.90);border:1px solid rgba(148,163,184,.3);z-index:30;opacity:0;pointer-events:none;transition:opacity .2s}
#ctrlBar.show{opacity:1;pointer-events:auto}
#ctrlBar button{background:#1e293b;color:#f8fafc;border:1px solid #334155;border-radius:999px;padding:6px 12px;font-size:12px;font-weight:600;cursor:pointer}
#ctrlBar button.on{background:#0284c7;border-color:#38bdf8}
</style>
</head>
<body>
<div id="recRing"></div>
<div id="recBadge"><span id="recDot"></span>REC ON AIR</div>
<div id="songHeader">StudioLyric 无线提词屏</div>
<div id="cueBox"><div id="cueText">准备进唱</div><div id="cueDots"></div></div>
<div id="stage">
  <div id="emptyTip">已连接 StudioLyric 无线提词服务<br>等待控制室加载歌词...</div>
  <div id="linesWrap"></div>
</div>
<div id="hud"><span id="hudLeft">连接中...</span><span id="hudRight">00:00</span></div>
<div id="progressTrack"><div id="progressFill"></div></div>
<div id="ctrlBar">
  <button id="btnFontDown">A-</button>
  <button id="btnFontUp">A+</button>
  <button id="btnWhole">整行亮</button>
  <button id="btnLayout">双行KTV</button>
  <button id="btnMirror">镜像</button>
  <button id="btnLang">EN</button>
  <button id="btnFull">全屏</button>
</div>
)HTML") + R"HTML(<script>
let doc=null,app={},st={t:0,playing:false,rec:false,bpm:120,bar:1,beat:1,sigNum:4,sigDen:4,offsetMs:0,manualIdx:-1,lang:'zh',rev:0};
let lastFetchPerf=performance.now(),smoothT=0,loadedRev=0,totalDur=0;
let localScale=1.0,localMirror=false,localLayoutOverride=null,localWholeOverride=null,localLangOverride=null,ctrlTimer=null,wakeLock=null;

const stage=document.getElementById('stage'),linesWrap=document.getElementById('linesWrap'),
emptyTip=document.getElementById('emptyTip'),recRing=document.getElementById('recRing'),
recBadge=document.getElementById('recBadge'),songHeader=document.getElementById('songHeader'),
cueBox=document.getElementById('cueBox'),cueText=document.getElementById('cueText'),
cueDots=document.getElementById('cueDots'),hudLeft=document.getElementById('hudLeft'),
hudRight=document.getElementById('hudRight'),progressFill=document.getElementById('progressFill'),
ctrlBar=document.getElementById('ctrlBar');

function isEn(){return (localLangOverride||st.lang||app.lang||'zh')==='en';}
function applyWebLang(){
  const en=isEn();
  document.title=en?'StudioLyric · Wireless Teleprompter':'StudioLyric · 无线提词屏';
  emptyTip.innerHTML=en?'Connected to StudioLyric Cast<br>Waiting for lyrics from the studio...':'已连接 StudioLyric 无线提词服务<br>等待控制室加载歌词...';
  document.getElementById('btnWhole').textContent=en?'Whole':'整行亮';
  document.getElementById('btnLayout').textContent=en?'Dual KTV':'双行KTV';
  document.getElementById('btnMirror').textContent=en?'Mirror':'镜像';
  document.getElementById('btnLang').textContent=en?'中文':'EN';
  document.getElementById('btnFull').textContent=en?'Full':'全屏';
}

function fmt(sec){sec=Math.max(0,sec);const m=Math.floor(sec/60),s=Math.floor(sec%60);return String(m).padStart(2,'0')+':'+String(s).padStart(2,'0');}
function escHtml(s){return (s||'').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/∨/g,'<span class="breath">∨</span>');}

async function reqWakeLock(){try{if('wakeLock' in navigator&&!wakeLock)wakeLock=await navigator.wakeLock.request('screen');}catch(e){}}
document.addEventListener('visibilitychange',()=>{if(document.visibilityState==='visible')reqWakeLock();});

document.body.addEventListener('click',e=>{
  if(e.target.closest('#ctrlBar'))return;
  reqWakeLock();
  ctrlBar.classList.toggle('show');
  clearTimeout(ctrlTimer);
  if(ctrlBar.classList.contains('show'))ctrlTimer=setTimeout(()=>ctrlBar.classList.remove('show'),5000);
});
document.getElementById('btnFontDown').onclick=()=>{localScale=Math.max(0.55,localScale-0.1);applyTheme();};
document.getElementById('btnFontUp').onclick=()=>{localScale=Math.min(1.8,localScale+0.1);applyTheme();};
document.getElementById('btnMirror').onclick=e=>{localMirror=!localMirror;e.target.classList.toggle('on',localMirror);applyTheme();};
document.getElementById('btnWhole').onclick=e=>{
  const cur=localWholeOverride!==null?localWholeOverride:((app.hlMode||0)===2);
  localWholeOverride=!cur;
  e.target.classList.toggle('on',localWholeOverride);
};
document.getElementById('btnLayout').onclick=e=>{
  const cur=localLayoutOverride!==null?localLayoutOverride:(app.layout||0);
  localLayoutOverride=cur===0?1:0;
  e.target.classList.toggle('on',localLayoutOverride===1);
};
document.getElementById('btnLang').onclick=()=>{
  localLangOverride=isEn()?'zh':'en';
  applyWebLang();
};
document.getElementById('btnFull').onclick=()=>{
  if(!document.fullscreenElement)document.documentElement.requestFullscreen?.().catch(()=>{});
  else document.exitFullscreen?.().catch(()=>{});
};

function applyTheme(){
  const root=document.documentElement.style;
  const bg=app.bg||'#090b10',bg2=app.bg2||'#132033',hl=app.highlight||'#38bdf8',un=app.unsung||'#94a3b8';
  root.setProperty('--bg',bg);root.setProperty('--bg2',bg2);root.setProperty('--hl',hl);root.setProperty('--unsung',un);
  root.setProperty('--active-base',app.light?'#0f172a':'#f8fafc');
  const basePx=Math.min(Math.max(22,(app.fontSize||52)*localScale),Math.max(24,window.innerWidth*0.072*localScale));
  root.setProperty('--font',basePx.toFixed(1)+'px');
  document.body.style.background=(app.bgMode===0)?bg:`radial-gradient(circle at 50% 42%, ${bg2}, ${bg} 78%)`;
  stage.classList.toggle('mirror',Boolean(app.mirror)^localMirror);
}

async function fetchLyrics(){
  try{
    const r=await fetch('/api/lyrics',{cache:'no-store'});
    if(!r.ok)return;
    doc=await r.json();
    loadedRev=doc.rev||0;
    app=doc.appearance||{};
    totalDur=0;
    if(doc.lines&&doc.lines.length){
      const last=doc.lines[doc.lines.length-1];
      totalDur=Math.max(10,(last.t||0)+5);
    }
    songHeader.textContent=(doc.title||'StudioLyric')+(doc.artist?('  ·  '+doc.artist):'');
    applyWebLang();
    applyTheme();
  }catch(e){}
}

async function pollState(){
  try{
    const r=await fetch('/api/state',{cache:'no-store'});
    if(r.ok){
      const next=await r.json();
      const langChanged=(next.lang!==st.lang);
      st=next;
      if(langChanged)applyWebLang();
      if(!st.playing||Math.abs(st.t-smoothT)>0.08)smoothT=st.t;
      else smoothT+=(st.t-smoothT)*0.4;
      lastFetchPerf=performance.now();
      if(st.rev&&st.rev!==loadedRev)fetchLyrics();
    }
  }catch(e){hudLeft.textContent=isEn()?'Reconnecting...':'等待重连...';}
  setTimeout(pollState,75);
}

function evalState(lines,t){
  const sing=lines.filter(l=>l.text&&l.text.trim().length>0);
  if(!sing.length)return{sing,idx:-1,prog:0,beforeFirst:false,pre:false,interlude:false,cd:0,untimed:false};
  const timedSing=sing.filter(l=>l.timed!==false&&l.t>=0);
  if(!timedSing.length){
    const mIdx=Math.max(0,Math.min(sing.length-1,(st.manualIdx>=0?st.manualIdx:0)));
    return{sing,idx:mIdx,prog:1,beforeFirst:false,pre:false,interlude:false,cd:0,untimed:true};
  }
  const bpm=Math.max(20,st.bpm||120),sigNum=Math.max(2,Math.min(8,st.sigNum||4)),sigDen=Math.max(1,st.sigDen||4);
  const beatSec=(60/bpm)*(4/sigDen);
  const cueWin=(app.beatCount!==false)?Math.max(1.5,Math.min(5.0,sigNum*beatSec+0.12)):4.0;
  if(t<timedSing[0].t){
    const rem=Math.max(0,timedSing[0].t-t);
    return{sing:timedSing,idx:-1,prog:0,beforeFirst:true,pre:(timedSing[0].t>=2.0&&rem<=cueWin),interlude:false,cd:rem,untimed:false};
  }
  let idx=0;
  for(let i=0;i<timedSing.length;i++){if(t>=timedSing[i].t)idx=i;else break;}
  const cur=timedSing[idx],nxt=idx+1<timedSing.length?timedSing[idx+1]:null;
  let endSec=nxt?nxt.t:cur.t+Math.max(2.2,Math.min(5.5,cur.text.length*0.3));
  if(cur.words&&cur.words.length)endSec=Math.min(nxt?nxt.t:1e9,Math.max(cur.t+0.15,cur.words[cur.words.length-1].e));
  else if(cur.end>cur.t)endSec=Math.min(nxt?nxt.t:1e9,cur.end);
  else if(nxt&&nxt.t-cur.t>5.5)endSec=Math.min(nxt.t,cur.t+Math.max(2.2,Math.min(5.5,cur.text.length*0.3)));

  let interlude=false,cd=0;
  if(nxt){
    const silentGap=Math.max(0,nxt.t-endSec);
    const rem=Math.max(0,nxt.t-t);
    if(silentGap>=4.0&&t>=endSec&&rem<=cueWin){interlude=true;cd=rem;}
  }
  const wholeMode=localWholeOverride!==null?localWholeOverride:((app.hlMode||0)===2);
  if(wholeMode)return{sing:timedSing,idx,prog:1,beforeFirst:false,pre:false,interlude,cd,untimed:false};
  let prog=Math.max(0,Math.min(1,(t-cur.t)/Math.max(0.05,endSec-cur.t)));
  if((app.hlMode||0)===0&&cur.words&&cur.words.length){
    const ws=cur.words;
    let totalLen=0;ws.forEach(w=>totalLen+=Math.max(1,w.w.length));
    let done=0,found=false;
    for(const w of ws){
      const wl=Math.max(1,w.w.length);
      if(t<w.s){prog=done/totalLen;found=true;break;}
      if(t<=w.e){prog=(done+wl*Math.max(0,Math.min(1,(t-w.s)/Math.max(0.01,w.e-w.s))))/totalLen;found=true;break;}
      done+=wl;
    }
    if(!found)prog=1;
  }
  return{sing:timedSing,idx,prog,beforeFirst:false,pre:false,interlude,cd,untimed:false};
}

function buildHeroHtml(line,prog){
  const col=line.grpColor||app.highlight||'#38bdf8';
  let badges='';
  if(line.sec||line.grpName||line.note){
    badges='<div class="badges">';
    if(line.sec)badges+=`<span class="pill" style="color:${app.unsung||'#94a3b8'}">${escHtml(line.sec)}</span>`;
    if(line.grpName)badges+=`<span class="pill" style="color:${col}">${escHtml(line.grpName)}</span>`;
    if(line.note)badges+=`<span class="pill" style="color:#34d399">♫ ${escHtml(line.note)}</span>`;
    badges+='</div>';
  }
  const pct=(prog*100).toFixed(2)+'%';
  const safeText=escHtml(line.text);
  return `${badges}<div class="heroInner"><span class="accentBar" style="background:${col};box-shadow:0 0 12px ${col}"></span><div class="karaokeText"><span class="baseLayer">${safeText}</span><span class="sweepLayer" style="width:${pct};color:${col}">${safeText}</span></div></div>`;
}

function render(){
  const now=performance.now();
  const dt=Math.min(0.1,(now-lastFetchPerf)/1000);
  const tNow=st.playing?(smoothT+dt):smoothT;

  recRing.classList.toggle('on',!!st.rec);
  recBadge.classList.toggle('on',!!st.rec);

  if(!doc||!doc.lines||!doc.lines.length){
    emptyTip.style.display='block';linesWrap.innerHTML='';cueBox.classList.remove('on');
  }else{
    emptyTip.style.display='none';
    const ev=evalState(doc.lines,tNow);
    const layout=localLayoutOverride!==null?localLayoutOverride:(app.layout||0);
    let html='';

    if(layout===1){
      const idx=ev.idx;
      let topIdx=-1,botIdx=-1,topHero=false,botHero=false;
      if(ev.beforeFirst||idx<0){topIdx=0;botIdx=ev.sing.length>1?1:-1;}
      else if(idx%2===0){topIdx=idx;botIdx=idx+1<ev.sing.length?idx+1:-1;topHero=true;}
      else{botIdx=idx;topIdx=idx+1<ev.sing.length?idx+1:-1;botHero=true;}
      const mk=(i,h)=>i<0?'':(h?`<div class="lineRow hero">${buildHeroHtml(ev.sing[i],ev.prog)}</div>`:`<div class="lineRow next1"><div class="subText">${escHtml(ev.sing[i].text)}</div></div>`);
      html=mk(topIdx,topHero)+mk(botIdx,botHero);
    }else{
      if(ev.beforeFirst){
        html+=`<div class="lineRow next1" style="opacity:.92;transform:scale(.9)"><div class="subText" style="color:var(--active-base)">${escHtml(ev.sing[0].text)}</div></div>`;
        if(ev.sing.length>1)html+=`<div class="lineRow next2"><div class="subText">${escHtml(ev.sing[1].text)}</div></div>`;
      }else{
        if(ev.idx-1>=0)html+=`<div class="lineRow prev"><div class="subText">${escHtml(ev.sing[ev.idx-1].text)}</div></div>`;
        html+=`<div class="lineRow hero">${buildHeroHtml(ev.sing[ev.idx],ev.prog)}</div>`;
        if(ev.idx+1<ev.sing.length)html+=`<div class="lineRow next1"><div class="subText">${escHtml(ev.sing[ev.idx+1].text)}</div></div>`;
        if(ev.idx+2<ev.sing.length)html+=`<div class="lineRow next2"><div class="subText">${escHtml(ev.sing[ev.idx+2].text)}</div></div>`;
      }
    }
    linesWrap.innerHTML=html;

    // 拍点倒数/间奏提示
    if(ev.pre||ev.interlude){
      cueBox.classList.add('on');
      const bpm=Math.max(20,st.bpm||120),sigNum=Math.max(2,Math.min(8,st.sigNum||4)),sigDen=Math.max(1,st.sigDen||4);
      const beatSec=(60/bpm)*(4/sigDen),beatsLeft=ev.cd/beatSec;
      const useBeat=app.beatCount!==false;
      const dots=useBeat?sigNum:5;
      const lit=useBeat?Math.min(dots,Math.max(0,Math.ceil(beatsLeft))):Math.min(5,Math.max(0,Math.ceil(ev.cd)));
      const en=isEn();
      const title=ev.pre?(en?'GET READY':'准备进唱'):(en?'INTERLUDE':'间奏倒数');
      const beatTxt=en?` · ${Math.max(1,lit)} ${Math.max(1,lit)===1?'beat':'beats'} (${ev.cd.toFixed(1)}s)`:` · 剩 ${Math.max(1,lit)} 拍 (${ev.cd.toFixed(1)}s)`;
      cueText.textContent=title+(useBeat&&beatsLeft<=sigNum+0.2?beatTxt:` · ${ev.cd.toFixed(1)}s`);
      let dHtml='';
      for(let i=0;i<dots;i++)dHtml+=`<span class="dot ${i===0&&useBeat?'down':''} ${i<lit?'lit':''}"></span>`;
      cueDots.innerHTML=dHtml;
    }else{
      cueBox.classList.remove('on');
    }
  }

  const en=isEn();
  const ratio=totalDur>0?Math.max(0,Math.min(1,tNow/totalDur)):0;
  progressFill.style.width=(ratio*100).toFixed(2)+'%';
  const statusStr=st.rec?(en?'● REC':'● 录音中'):(st.host?(st.playing?(en?'● DAW Playing':'● 宿主播放中'):(en?'● DAW Ready':'● 宿主就绪')):(en?'● Standalone':'● 独立试播'));
  hudLeft.textContent=statusStr+(st.hasBeat?`  ·  Bar ${st.bar}.${st.beat} (${st.sigNum}/${st.sigDen})`:'')+`  ·  ${(st.bpm||120).toFixed(1)} BPM`;
  hudRight.textContent=(st.offsetMs?`${en?'Offset ':'偏移 '}${st.offsetMs>0?'+':''}${st.offsetMs}ms  ·  `:'')+fmt(tNow)+(totalDur>0?' / '+fmt(totalDur):'');

  requestAnimationFrame(render);
}

window.addEventListener('resize',applyTheme);
fetchLyrics();
pollState();
requestAnimationFrame(render);
</script>
</body>
</html>)HTML";
    return html;
}

} // namespace studiolyric
