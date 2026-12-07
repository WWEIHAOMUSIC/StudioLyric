<div align="center">

<img src="docs/assets/banner.png" alt="StudioLyric Banner" width="100%" />

# StudioLyric

**Zero-latency DAW Lyric Teleprompter & Wireless iPad Sync Plugin for Vocal Booths**

Built for **Studio One**, **Cubase**, and any VST3 host — by **Weihao-music (青岛伟豪音乐)**

[简体中文](README_CN.md) · **English** · [Download Latest Release](https://github.com/WWEIHAOMUSIC/StudioLyric/releases) · [Support on Ko-fi ☕](https://ko-fi.com/weihaomusic)

[![License: AGPL v3](https://img.shields.io/badge/License-AGPL%20v3-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/macOS-Apple%20Silicon%20(arm64)-000000?logo=apple)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![Format](https://img.shields.io/badge/Format-VST3%20%2B%20Standalone-38BDF8.svg)](https://github.com/WWEIHAOMUSIC/StudioLyric/releases)
[![Framework](https://img.shields.io/badge/Built%20with-JUCE%208%20%2B%20C%2B%2B20-F59E0B.svg)](https://juce.com)
[![Ko-fi](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-Ko--fi-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/weihaomusic)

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

## Quick Installation (macOS Apple Silicon)

1. Download **`StudioLyric-v2.2.1-macOS-arm64.zip`** from the [GitHub Releases](https://github.com/WWEIHAOMUSIC/StudioLyric/releases) page and unzip it.
2. Double-click **`一键安装VST3.command`** (or manually copy `StudioLyric.vst3` into `~/Library/Audio/Plug-Ins/VST3/`).
3. Rescan plugins in **Studio One** or **Cubase**, insert **`StudioLyric`** on any track or bus, and drag in `sample_demo.lrc` or press `Cmd+V` to paste lyrics.
4. You can also launch **`StudioLyric.app`** standalone to prepare, edit, or tap-sync lyrics before the session starts.

> **macOS Gatekeeper Note**: Because open-source community builds are ad-hoc signed, if macOS displays a warning on first launch, run:
> ```bash
> xattr -cr ~/Library/Audio/Plug-Ins/VST3/StudioLyric.vst3
> ```

---

## Build from Source

Requirements: macOS 12+ (Apple Silicon), Xcode Command Line Tools, CMake 3.22+, Ninja.

```bash
git clone https://github.com/WWEIHAOMUSIC/StudioLyric.git
cd StudioLyric

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# Run unit tests
ctest --test-dir build --output-on-failure -V
```

JUCE 8 (`8.0.17-security`) is fetched automatically via CMake `FetchContent`.

---

## Support StudioLyric — Buy Me a Coffee

**StudioLyric** is 100% open-source and free to use under **GNU AGPLv3**. If it saved time in your vocal sessions or helped your artists deliver better takes, buying a coffee directly funds:

- **Windows VST3 & Standalone port** (Visual Studio + Direct2D + installer)
- **Apple Developer notarized macOS installers** (zero Gatekeeper prompts)
- **AI-assisted vocal alignment** & multi-language studio templates

<div align="center">

[![Buy Me a Coffee on Ko-fi](https://img.shields.io/badge/Support%20StudioLyric-Buy%20Me%20a%20Coffee%20on%20Ko--fi-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/weihaomusic)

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
- [ ] **v2.3**: Windows 10/11 VST3 + Standalone (`x64`) & GitHub Actions automated cross-platform builds
- [ ] **v2.4**: Signed & notarized macOS `.dmg` + Windows installer, vocal-track onset assist

---

## License

Copyright © 2026 **Weihao-music (青岛伟豪音乐)**.

This project is licensed under the **GNU Affero General Public License v3.0 (AGPL-3.0)** — see the [LICENSE](LICENSE) file for full details. Built with [JUCE 8](https://juce.com).
