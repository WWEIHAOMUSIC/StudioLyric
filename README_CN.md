<div align="center">

<img src="docs/assets/banner.png" alt="StudioLyric 封面图" width="100%" />

# StudioLyric

**专为录音棚打造的零延迟 DAW 同步歌词提词器与 iPad 无线投屏插件**

完美适配 **Studio One**、**Cubase** 等主流 VST3 宿主 —— **青岛伟豪音乐（Weihao-music）** 开源出品

[![English Docs](https://img.shields.io/badge/English-View%20English%20README-334155?style=for-the-badge)](README.md)
[![下载 v2.3.0](https://img.shields.io/badge/%E7%AB%8B%E5%8D%B3%E4%B8%8B%E8%BD%BD-v2.3.0%20macOS%20%2B%20Windows-0284C7?style=for-the-badge)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![爱发电支持](https://img.shields.io/badge/%E5%9B%BD%E5%86%85%E6%94%AF%E6%8C%81-%E7%88%B1%E5%8F%91%E7%94%B5%20(%E5%BE%AE%E4%BF%A1%2F%E6%94%AF%E4%BB%98%E5%AE%9D)-7C3AED?style=for-the-badge)](https://ifdian.net/a/weihaomusic)
[![Ko-fi](https://img.shields.io/badge/%E6%B5%B7%E5%A4%96%E6%89%93%E8%B5%8F-Ko--fi%20%E5%92%96%E5%95%A1-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/weihaomusic)

[![License: AGPL v3](https://img.shields.io/badge/License-AGPL%20v3-blue.svg)](LICENSE)
[![Platforms](https://img.shields.io/badge/%E6%94%AF%E6%8C%81%E5%B9%B3%E5%8F%B0-macOS%20arm64%20%7C%20Windows%20x64-000000.svg)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![Format](https://img.shields.io/badge/Format-VST3%20%2B%20Standalone-38BDF8.svg)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![UI Language](https://img.shields.io/badge/%E7%95%8C%E9%9D%A2%E8%AF%AD%E8%A8%80-%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87%20%2F%20English-10B981.svg)](#核心特性)
[![Framework](https://img.shields.io/badge/Built%20with-JUCE%208%20%2B%20C%2B%2B20-F59E0B.svg)](https://juce.com)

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
- **全界面中英文双语自适应**：首次启动自动跟随系统语言（中文系统默认简体中文，海外系统自动切 English），侧边栏底部与外观面板均支持一键热切 `中文 / EN`，主窗、独立副屏与 iPad 无线网页端实时联动。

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

## 30 秒快速安装（macOS & Windows）

### macOS（Apple Silicon `arm64`）
1. 前往 [GitHub Releases](https://github.com/WWEIHAOMUSIC/StudioLyric/releases) 下载最新版 **`StudioLyric-v2.3.0-macOS-arm64.zip`** 并解压。
2. 双击运行包内的 **`一键安装VST3.command`**（或手动将 `StudioLyric.vst3` 复制到 `~/Library/Audio/Plug-Ins/VST3/`）。
3. 在 **Studio One** 或 **Cubase** 中重新扫描插件，在任意音轨/总线上插入 **`StudioLyric`**，拖入 `sample_demo.lrc` 或按 `Cmd+V` 粘贴歌词即可使用。
4. 也可直接打开 **`StudioLyric.app`** 独立版，在正式开录前提前排版、敲点打轴和预览效果。

> **macOS 首次打开提示说明**：若系统提示「无法验证开发者」，在终端执行一行即可放行：
> ```bash
> xattr -cr ~/Library/Audio/Plug-Ins/VST3/StudioLyric.vst3
> ```

### Windows 10/11（`x64` Beta）
1. 前往 [GitHub Releases](https://github.com/WWEIHAOMUSIC/StudioLyric/releases) 下载最新版 **`StudioLyric-v2.3.0-Windows-x64.zip`** 并完整解压。
2. 双击运行 **`一键安装VST3.bat`**（会自动请求管理员权限复制到 `C:\Program Files\Common Files\VST3\`，也可手动复制）。
3. 重新打开 **Studio One** / **Cubase** 扫描插件即可加载，或直接运行 **`StudioLyric.exe`** 独立版。
4. 首次开启「局域网无线投屏」时若弹出 Windows 防火墙提示，请勾选允许**专用网络**访问，同一 Wi-Fi 下的 iPad / 手机即可扫码直连。

---

## 从源码编译

- **macOS**（Apple Silicon、Xcode CLT、CMake 3.22+、Ninja）：
  ```bash
  git clone https://github.com/WWEIHAOMUSIC/StudioLyric.git && cd StudioLyric
  cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
  cmake --build build --config Release
  ctest --test-dir build --output-on-failure -V
  ```
- **Windows**（Visual Studio 2022、CMake 3.22+）：
  ```powershell
  git clone https://github.com/WWEIHAOMUSIC/StudioLyric.git; cd StudioLyric
  cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
  cmake --build build --config Release --target StudioLyric_VST3 StudioLyric_Standalone LrcParserTests -- /m
  ctest --test-dir build -C Release --output-on-failure -V
  ```

CMake 会通过 `FetchContent` 自动拉取官方 JUCE 8（`8.0.17-security`）进行编译。

---

## ☕ 赏一杯咖啡，支持持续升级

**StudioLyric** 基于 **GNU AGPLv3** 完全免费开源。如果它帮你的录音棚节省了时间、让歌手唱得更稳更入戏，欢迎请作者喝一杯咖啡！你的每一份支持都将直接投入到：

- **Windows 版（VST3 + Standalone）跨平台移植与安装包**
- **Apple 开发者官方公证签名**（告别 macOS 安全拦截提示）
- **AI 音频自动对齐打轴** 与更多录音棚专属视觉主题

<div align="center">

[![爱发电支持](https://img.shields.io/badge/%E5%9B%BD%E5%86%85%E9%A6%96%E9%80%89-%E5%9C%A8%E7%88%B1%E5%8F%91%E7%94%B5%E8%B5%8F%E4%B8%80%E6%9D%AF%E5%92%96%E5%95%A1-7C3AED?style=for-the-badge)](https://ifdian.net/a/weihaomusic)
[![在 Ko-fi 赏一杯咖啡](https://img.shields.io/badge/%E6%B5%B7%E5%A4%96%E9%80%9A%E9%81%93-%E5%9C%A8%20Ko--fi%20%E8%B5%8F%E4%B8%80%E6%9D%AF%E5%92%96%E5%95%A1-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/weihaomusic)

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
- [x] **v2.3.0**：全软件中英文双语系统（自动跟随系统 + 一键热切，联动主窗/副屏/iPad 投屏）、Windows 10/11 (`x64` Beta) 移植与云端自动构建、爱发电国内支持通道
- [ ] **v2.4**：官方签名公证安装包、macOS Universal 通用版、音频人声节拍辅助自动对齐

---

## 开源协议

Copyright © 2026 **青岛伟豪音乐（Weihao-music）**。

本项目采用 **GNU Affero General Public License v3.0 (AGPL-3.0)** 开源协议，详见 [LICENSE](LICENSE)。基于 [JUCE 8](https://juce.com) 构建。
