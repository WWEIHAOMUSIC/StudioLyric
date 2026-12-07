<div align="center">

<img src="docs/assets/banner.png" alt="StudioLyric 封面图" width="100%" />

# StudioLyric

**专为录音棚打造的零延迟 DAW 同步歌词提词器与 iPad 无线投屏插件**

完美适配 **Studio One**、**Cubase** 等主流 VST3 宿主 —— **青岛伟豪音乐（Weihao-music）** 开源出品

**简体中文** · [English](README.md) · [下载最新版安装包](https://github.com/WWEIHAOMUSIC/StudioLyric/releases) · [赏一杯咖啡 ☕](https://ko-fi.com/weihaomusic)

[![License: AGPL v3](https://img.shields.io/badge/License-AGPL%20v3-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/macOS-Apple%20Silicon%20(arm64)-000000?logo=apple)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![Format](https://img.shields.io/badge/Format-VST3%20%2B%20Standalone-38BDF8.svg)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![Framework](https://img.shields.io/badge/Built%20with-JUCE%208%20%2B%20C%2B%2B20-F59E0B.svg)](https://juce.com)
[![Ko-fi](https://img.shields.io/badge/赏一杯咖啡-Ko--fi-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/weihaomusic)

</div>

---

## 告别纸质歌词翻页噪声、进拍犹豫与临时改词手忙脚乱

在实际人声录制中，传统打印歌词或静态文档总会拖慢录音节奏：弱声段翻纸有底噪、长间奏后歌手拿不准进唱拍点、客户刚发来的原创纯文本歌词没有时间轴、录音间不想多拉一根 HDMI 线……

**StudioLyric** 以 **0 采样延迟** 直接挂在 DAW 轨道上（单声道/立体声无损直通），把你的录音间副屏、甚至歌手手里的 **iPad / 手机浏览器**，直接变成专业级、随宿主精准走带与 REC 红灯联动的歌词提词器。

---

## 核心特性

- **宿主零延迟精准同步 + REC 红灯联动**：无锁读取 Studio One / Cubase 的播放头位置、BPM、小节拍点与录音状态；宿主按下录音时，主屏、副屏与 iPad 端同步亮起 `REC ON AIR` 呼吸红框，歌手一眼进入状态。
- **局域网零外网扫码无线投屏（关插件窗口也不断连）**：内置零依赖跨平台 HTTP 服务与 ISO 二维码生成。歌手用 iPad / 手机连同一 Wi-Fi 扫码即看 **60fps 流畅提词**（免装 App、支持独立调字号/镜像/双行 KTV/全屏防熄屏）；网络服务托管在音频处理器层，控制室关掉插件界面也不掉线。
- **专治原创歌曲「首次听就要录」**：
  - **一键粘贴智能排版（`Cmd+V`）**：直接粘贴微信/备忘录里的纯文本歌词，自动清洗空行与序号、识别段落（主歌/副歌/桥段）、剥离歌手角色（主唱/合唱/男/女）、提取括号内演唱提示（如 `（气声）`），并支持长句按标点智能断行。
  - **边听边敲点打轴（Tap-to-Sync）**：播放伴奏听一遍，随进唱按下 `空格` 即打点（内置 `-150ms` 人类反应提前量补偿），按 `E` 标记句尾以便精准识别长间奏；3 分钟把纯文本变成专业卡拉 OK 歌词。
  - **无时间轴也能直接提词**：刚粘贴进来还没打轴？直接用 `↑/↓` 方向键或滚轮手动翻句，副屏与 iPad 端同步联动。
- **三档高亮模式，告别逐字误差烦恼**：
  - **整行模式**：当前演唱行瞬间整行高亮，彻底不受网下逐字 LRC 误差干扰；
  - **扫色模式**：整行从左到右顺滑卡拉 OK 扫色；
  - **逐字模式**：精准解析增强型 LRC（`<mm:ss.xx>`）与网易云 YRC 逐字时间轴。
- **当前演唱行聚焦放大 + 严格间奏倒数**：正在演唱行自动放大至 `1.20x` 并配有聚光胶囊底衬与高对比亮色，上下预览句柔和退隐；节拍倒数灯**仅在前奏进主歌前及真实静默间奏（`>= 4秒`）结束前亮起**，慢歌长句中途绝不误触发。
- **独立副屏窗口 & 提词镜镜像**：一键弹出纯净无工具栏副屏拖至录音间显示器（双击全屏），支持一键水平镜像翻转（`M`）直连分光镜提词器，支持 `H` 键纯净模式。
- **全格式兼容与工程随存**：拖放导入 `.lrc`、逐字 `.lrc`、`.yrc`、`.srt`（保留精确句尾时间）、`.txt`，内置 UTF-8 / GB18030 / GBK / Big5 编码自动识别；支持导出 `.lrc` / `.srt`，所有歌词与外观配置随 DAW 工程自动保存恢复。

---

## 录音棚工作流示意

```mermaid
flowchart LR
    DAW["DAW 宿主<br/>Studio One / Cubase<br/>(走带 / BPM / 拍点 / REC)"] -->|零延迟无损直通| Plugin["StudioLyric VST3<br/>控制室主界面"]
    Plugin -->|独立纯净窗口| Booth["录音间第二显示器<br/>全屏 · 提词镜镜像 · REC 红灯"]
    Plugin -->|局域网扫码投屏<br/>无需外网 · 免装 App| iPad["歌手 iPad / 手机浏览器<br/>60fps 实时同步提词"]
    Raw["纯文本 / LRC / YRC / SRT"] -->|粘贴 / 拖放 / 敲点打轴| Plugin
```

---

## 30 秒快速安装（macOS Apple Silicon）

1. 前往 [GitHub Releases](https://github.com/WWEIHAOMUSIC/StudioLyric/releases) 下载最新版 **`StudioLyric-v2.2.1-macOS-arm64.zip`** 并解压。
2. 双击运行包内的 **`一键安装VST3.command`**（或手动将 `StudioLyric.vst3` 复制到 `~/Library/Audio/Plug-Ins/VST3/`）。
3. 在 **Studio One** 或 **Cubase** 中重新扫描插件，在任意音轨/总线上插入 **`StudioLyric`**，拖入包内自带的 `sample_demo.lrc` 或按 `Cmd+V` 粘贴歌词即可使用。
4. 也可直接打开 **`StudioLyric.app`** 独立版，在正式开录前提前排版、敲点打轴和预览效果。

> **macOS 首次打开提示说明**：开源社区版采用本地签名，若系统提示「无法验证开发者」，在终端执行一行即可放行：
> ```bash
> xattr -cr ~/Library/Audio/Plug-Ins/VST3/StudioLyric.vst3
> ```

---

## 从源码编译

环境要求：macOS 12+（Apple Silicon）、Xcode Command Line Tools、CMake 3.22+、Ninja。

```bash
git clone https://github.com/WWEIHAOMUSIC/StudioLyric.git
cd StudioLyric

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# 运行单元测试
ctest --test-dir build --output-on-failure -V
```

CMake 会通过 `FetchContent` 自动拉取官方 JUCE 8（`8.0.17-security`）进行编译。

---

## ☕ 赏一杯咖啡，支持持续升级

**StudioLyric** 基于 **GNU AGPLv3** 完全免费开源。如果它帮你的录音棚节省了时间、让歌手唱得更稳更入戏，欢迎请作者喝一杯咖啡！你的每一份支持都将直接投入到：

- **Windows 版（VST3 + Standalone）跨平台移植与安装包**
- **Apple 开发者官方公证签名**（告别 macOS 安全拦截提示）
- **AI 音频自动对齐打轴** 与更多录音棚专属视觉主题

<div align="center">

[![在 Ko-fi 赏一杯咖啡](https://img.shields.io/badge/支持持续开发-在%20Ko--fi%20赏一杯咖啡-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/weihaomusic)

</div>

---

## 关注微信公众号加入录音师交流群

欢迎扫码关注 **青岛伟豪唱片** 微信公众号，在这里你可以：
- 第一时间收到 **StudioLyric 新版本发布通知**（包含 Windows 版内测资格）；
- 获取录音棚精选示范歌词包、使用技巧与 Studio One / Cubase 联动教程；
- 直接反馈使用痛点、投票决定下一个优先开发的新功能，与同行录音师交流。

<div align="center">
  <img src="docs/assets/wechat_mp_qr.jpeg" alt="青岛伟豪唱片微信公众号二维码" width="210" />
  <br />
  <sub><b>微信扫一扫关注「青岛伟豪唱片」</b> · 青岛伟豪音乐（Weihao-music）</sub>
</div>

> 如需 **录音棚专属品牌定制版、多间录音室部署协助、音频工作流咨询或商业闭源授权**，欢迎通过微信公众号联系或提交 [GitHub Issue](https://github.com/WWEIHAOMUSIC/StudioLyric/issues)。

---

## 开源迭代路线图

- [x] **v2.0**：暗黑录音棚 UI 重构、逐字 LRC/YRC 解析、REC 红灯联动、节拍倒数灯、歌手分组色标、独立副屏与提词镜镜像
- [x] **v2.1**：当前演唱行放大与聚光聚焦、SubRip `.srt` 导入导出、零依赖局域网二维码 iPad 无线投屏
- [x] **v2.2**：前奏/真间奏精准倒数引擎、整行高亮不扫色模式、纯文本粘贴智能排版、原创歌敲点打轴工作台与手动翻句
- [x] **v2.2.1**：GNU AGPLv3 正式开源发布、插件内置「关于与支持」弹窗、Ko-fi 赞赏与公众号社区接入
- [ ] **v2.3**：Windows 10/11 VST3 & Standalone 独立版移植 + GitHub Actions 自动构建
- [ ] **v2.4**：官方签名公证安装包、音频人声节拍辅助自动对齐

---

## 开源协议

Copyright © 2026 **青岛伟豪音乐（Weihao-music）**。

本项目采用 **GNU Affero General Public License v3.0 (AGPL-3.0)** 开源协议，详见 [LICENSE](LICENSE)。基于 [JUCE 8](https://juce.com) 构建。
