<div align="center">

<img src="docs/assets/banner.png" alt="StudioLyric Banner" width="100%" />

# StudioLyric

**Zero-latency DAW Lyric Teleprompter & Wireless iPad Sync Plugin for Vocal Booths**

Built for **Studio One**, **Cubase**, and any VST3 host — by **Weihao-music (青岛伟豪音乐)**

[![中文文档 README_CN](https://img.shields.io/badge/%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-%E6%9F%A5%E7%9C%8B%E4%B8%AD%E6%96%87%E8%AF%B4%E6%98%8E-E11D48?style=for-the-badge)](README_CN.md)
[![Download v2.3.0](https://img.shields.io/badge/Download-v2.3.0%20macOS%20%2B%20Windows-0284C7?style=for-the-badge)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![Ko-fi](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-Ko--fi-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/weihaomusic)
[![Afdian](https://img.shields.io/badge/%E7%88%B1%E5%8F%91%E7%94%B5-Afdian%20(CN)-7C3AED?style=for-the-badge)](https://ifdian.net/a/weihaomusic)

[![License: AGPL v3](https://img.shields.io/badge/License-AGPL%20v3-blue.svg)](LICENSE)
[![Platforms](https://img.shields.io/badge/Platforms-macOS%20arm64%20%7C%20Windows%20x64-000000.svg)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![Format](https://img.shields.io/badge/Format-VST3%20%2B%20Standalone-38BDF8.svg)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![UI Language](https://img.shields.io/badge/UI-English%20%2F%20%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-10B981.svg)](#key-features)
[![Framework](https://img.shields.io/badge/Built%20with-JUCE%208%20%2B%20C%2B%2B20-F59E0B.svg)](https://juce.com)

</div>

---

## Stop Paper Rustling and Off-Beat Entrances in the Vocal Booth

Recording vocalists with printed sheets or static PDFs slows down every take: pages turn during quiet phrases, singers miss entries after long interludes, and engineers waste studio time re-aligning scratch lyrics for brand-new original demos.

**StudioLyric** sits directly on any audio track in your DAW with **0 samples of audio latency** and turns your booth display — or any singer's iPad/phone over local Wi-Fi — into a frame-accurate, REC-aware lyric teleprompter.

---

## Key Features

- **Frame-Accurate DAW Timeline Sync (0-Sample Latency)**: Reads host playhead time, BPM, bar/beat grid, and **REC transport state** directly from Studio One / Cubase with lock-free atomic precision. Audio passes through bit-for-bit untouched (Mono & Stereo).
- **Zero-App Wireless iPad / Phone Casting**: Built-in cross-platform local HTTP server + QR code popover. Vocalists scan with any phone or iPad on the same Wi-Fi to get a **60fps offline web teleprompter** (with independent font zoom, mirror flip, fullscreen, and Screen Wake Lock). Hosted in the audio processor, so **closing the DAW plugin window never disconnects the booth iPad**.
- **Built for First-Take Original Songs (Smart Paste & Tap-to-Sync)**:
  - Press `Cmd+V` to paste raw lyrics from WeChat/Notes — auto-cleans blank lines, numbers, detects sections (`Verse`/`Chorus`/`主歌`/`副歌`), singer roles, and vocal cues (`(whisper)` / `（气声）`), and optionally splits long phrases.
  - Hit **Tap-to-Sync (`Space`)** while playing the rough mix once (with `-150ms` human-reaction compensation + `E` to mark phrase endings) to turn raw text into a timed karaoke file in under 3 minutes.
  - Even without timestamps, use **arrow keys / scroll wheel** to manually step lyrics live (synced to the booth display and iPad).
- **Three Highlight Modes — Zero Word-Timing Frustration**:
  - **Whole-Line Focus** (instant full-line highlight without sweep jitter — ideal when downloaded word timings are slightly off)
  - **Line Sweep** (smooth left-to-right karaoke fill)
  - **Word-by-Word Karaoke** (Enhanced LRC `<mm:ss.xx>` & NetEase YRC)
- **Active-Line Spotlight & Smart Intro/Interlude Countdown**: The active vocal line scales up (`1.20x`) with a subtle spotlight backdrop and crisp color separation from preview lines. Beat-locked countdown lamps appear **only before the intro entry and after true silent interludes (`>= 4s`)**, never mid-phrase.
- **Detached Booth Window & Glass Teleprompter Mirror**: Pop out a clean secondary window to your vocal booth monitor (double-click for fullscreen), toggle **horizontal mirror flip (`M`)** for beam-splitter glass teleprompters, and display pulsing **REC ON AIR** red borders when recording.
- **Full Format & Encoding Support**: Drag-and-drop `.lrc`, Enhanced word-by-word `.lrc`, `.yrc`, `.srt` (with exact phrase end times), and `.txt` — with automatic UTF-8 / GB18030 / GBK / Big5 encoding detection. Export back to `.lrc` or `.srt`, with full DAW project state recall.
- **Native Bilingual UI (English & 简体中文)**: Automatically follows your macOS system language on first launch, with a one-click **`EN / 中文`** toggle in the sidebar and style drawer — synced seamlessly across the main plugin, detached booth window, and wireless iPad browser client.

---

## How It Works

```mermaid
flowchart LR
    DAW["DAW Host<br/>Studio One / Cubase<br/>(Time, BPM, Beat, REC)"] -->|0-Sample Pass-Through| Plugin["StudioLyric VST3<br/>Main Control Window"]
    Plugin -->|Secondary Monitor| Booth["Detached Booth Window<br/>Fullscreen · Mirror Flip · REC Light"]
    Plugin -->|Local Wi-Fi QR Code<br/>No Internet Required| iPad["Vocalist iPad / Phone<br/>60fps Browser Teleprompter"]
    Raw["Raw Text / LRC / YRC / SRT"] -->|Paste / Drag / Tap-to-Sync| Plugin
```

---

## Quick Installation (macOS & Windows)

### macOS (Apple Silicon `arm64`)
1. Download **`StudioLyric-v2.3.0-macOS-arm64.zip`** from [GitHub Releases](https://github.com/WWEIHAOMUSIC/StudioLyric/releases) and unzip it.
2. Double-click **`一键安装VST3.command`** (or manually copy `StudioLyric.vst3` into `~/Library/Audio/Plug-Ins/VST3/`).
3. Rescan plugins in **Studio One** or **Cubase**, insert **`StudioLyric`** on any track, and drag in `sample_demo.lrc` or press `Cmd+V` to paste lyrics.
4. You can also launch **`StudioLyric.app`** standalone to prepare, edit, or tap-sync lyrics before the session starts.

> **macOS Gatekeeper Note**: If macOS displays an unverified developer prompt on first launch, run:
> ```bash
> xattr -cr ~/Library/Audio/Plug-Ins/VST3/StudioLyric.vst3
> ```

### Windows 10/11 (`x64` Beta)
1. Download **`StudioLyric-v2.3.0-Windows-x64.zip`** from [GitHub Releases](https://github.com/WWEIHAOMUSIC/StudioLyric/releases) and unzip it.
2. Double-click **`一键安装VST3.bat`** (or manually copy `StudioLyric.vst3` into `C:\Program Files\Common Files\VST3\`).
3. Rescan VST3 plugins in **Studio One** or **Cubase**, or run **`StudioLyric.exe`** standalone.
4. When using Wireless iPad Cast for the first time, allow Private Networks in the Windows Firewall prompt so your iPad on the same Wi-Fi can connect.

---

## Build from Source

- **macOS** (Apple Silicon, Xcode CLT, CMake 3.22+, Ninja):
  ```bash
  git clone https://github.com/WWEIHAOMUSIC/StudioLyric.git && cd StudioLyric
  cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
  cmake --build build --config Release
  ctest --test-dir build --output-on-failure -V
  ```
- **Windows** (Visual Studio 2022, CMake 3.22+):
  ```powershell
  git clone https://github.com/WWEIHAOMUSIC/StudioLyric.git; cd StudioLyric
  cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
  cmake --build build --config Release --target StudioLyric_VST3 StudioLyric_Standalone LrcParserTests -- /m
  ctest --test-dir build -C Release --output-on-failure -V
  ```

JUCE 8 (`8.0.17-security`) is fetched automatically via CMake `FetchContent`.

---

## Support StudioLyric — Buy Me a Coffee

**StudioLyric** is 100% open-source and free to use under **GNU AGPLv3**. If it saved time in your vocal sessions or helped your artists deliver better takes, buying a coffee directly funds:

- **Windows VST3 & Standalone port** (Visual Studio + Direct2D + installer)
- **Apple Developer notarized macOS installers** (zero Gatekeeper prompts)
- **AI-assisted vocal alignment** & multi-language studio templates

<div align="center">

[![Buy Me a Coffee on Ko-fi](https://img.shields.io/badge/International-Buy%20Me%20a%20Coffee%20(Ko--fi)-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/weihaomusic)
[![Support on Afdian](https://img.shields.io/badge/China%20Mainland-%E7%88%B1%E5%8F%91%E7%94%B5%20Afdian-7C3AED?style=for-the-badge)](https://ifdian.net/a/weihaomusic)

</div>

---

## Community & Studio Support (WeChat Official Account)

Chinese-speaking engineers, vocal producers, and recording studios are welcome to scan and follow **青岛伟豪唱片 (Weihao-music)** on WeChat for release notifications, curated lyric packs, feature voting, and studio workflow discussions:

<div align="center">
  <img src="docs/assets/wechat_mp_qr.jpeg" alt="青岛伟豪唱片 WeChat Official Account QR" width="200" />
  <br />
  <sub><b>微信公众号：青岛伟豪唱片</b> · 青岛伟豪音乐 (Weihao-music)</sub>
</div>

Looking for **custom studio branding, multi-booth deployment, or commercial dual-licensing**? Reach out via [GitHub Issues](https://github.com/WWEIHAOMUSIC/StudioLyric/issues) or our WeChat Official Account.

---

## Roadmap

- [x] **v2.0**: Studio dark UI, Enhanced word-by-word LRC/YRC, REC ON AIR light, beat-locked countdown, singer roles, detached booth window, mirror flip
- [x] **v2.1**: Active-line visual spotlight & zoom, SubRip `.srt` import/export, zero-dependency LAN QR wireless iPad casting
- [x] **v2.2**: Strict intro/interlude countdown engine, Whole-Line highlight mode, Smart Paste auto-formatter, Tap-to-Sync workbench, manual stepping
- [x] **v2.2.1**: Open-source release (AGPLv3), embedded About & Support panel, Ko-fi & WeChat community integration
- [x] **v2.3.0**: Full bilingual UI (English / 简体中文 auto-detect + one-click switch across desktop, booth & iPad), Windows 10/11 (`x64` Beta) port + GitHub Actions CI, and Afdian support
- [ ] **v2.4**: Signed & notarized macOS `.dmg` + Windows installer, macOS Universal (`arm64` + `x86_64`), vocal-track onset assist

---

## License

Copyright © 2026 **Weihao-music (青岛伟豪音乐)**.

This project is licensed under the **GNU Affero General Public License v3.0 (AGPL-3.0)** — see the [LICENSE](LICENSE) file for full details. Built with [JUCE 8](https://juce.com).
